// Round 190sx (issue #149): SoundFont presets as DirectWave programs, .gig release triggers / key switches / compressed
// samples, unprotected Kontakt instruments, and DirectWave's LYNX zone record (release samples, key switches). Every
// fixture is generated here from the format descriptions (docs/analise/REA_rodada190sx.md); no third-party content.
#include "core/DirectWave.h"
#include "core/DirectWaveState.h"
#include "core/GigFile.h"
#include "core/Inflate.h"
#include "core/KontaktFile.h"
#include "core/SamplerImport.h"
#include "core/SoundFontProgram.h"

namespace formats190sx
{
using formats190ii::Bytes;
using formats190ii::riffChunk;
using formats190ii::riffList;

// ------------------------------------------------------------------------------------------------ a SoundFont writer
struct Gen { int oper, amount; };
struct SfZone { std::vector<Gen> gens; };   // (the instrument / sample id generator last, when there is one)
struct SfInstrument { std::string name; std::vector<SfZone> zones; };
struct SfPreset { std::string name; int bank, program; std::vector<SfZone> zones; };
struct SfSample { std::string name; std::vector<std::int16_t> pcm; int loopStart, loopEnd, rate, pitch, correction; };

void name20 (Bytes& o, const std::string& s)
{
    for (int i = 0; i < 20; ++i)
        o.u8 (i < (int) s.size() ? (unsigned) (unsigned char) s[(std::size_t) i] : 0u);
}

std::vector<std::uint8_t> sf2 (const std::vector<SfPreset>& presets, const std::vector<SfInstrument>& instruments, const std::vector<SfSample>& samples)
{
    Bytes smpl;
    std::vector<std::uint32_t> starts;
    for (const auto& s : samples)
    {
        starts.push_back ((std::uint32_t) (smpl.b.size() / 2));
        for (const auto v : s.pcm)
            smpl.u16 ((unsigned) (std::uint16_t) v);
        for (int i = 0; i < 46; ++i)
            smpl.u16 (0);
    }
    Bytes phdr, pbag, pmod, pgen, inst, ibag, imod, igen, shdr;
    int bagIndex = 0, genIndex = 0;
    for (const auto& p : presets)
    {
        name20 (phdr, p.name);
        phdr.u16 ((unsigned) p.program); phdr.u16 ((unsigned) p.bank); phdr.u16 ((unsigned) bagIndex);
        phdr.u32 (0); phdr.u32 (0); phdr.u32 (0);
        for (const auto& z : p.zones)
        {
            pbag.u16 ((unsigned) genIndex); pbag.u16 (0);
            ++bagIndex;
            for (const auto& g : z.gens)
            {
                pgen.u16 ((unsigned) g.oper); pgen.u16 ((unsigned) (std::uint16_t) (std::int16_t) g.amount);
                ++genIndex;
            }
        }
    }
    name20 (phdr, "EOP");
    phdr.u16 (0); phdr.u16 (0); phdr.u16 ((unsigned) bagIndex); phdr.u32 (0); phdr.u32 (0); phdr.u32 (0);
    pbag.u16 ((unsigned) genIndex); pbag.u16 (0);
    for (int i = 0; i < 10; ++i) pmod.u8 (0);
    pgen.u32 (0);
    bagIndex = 0, genIndex = 0;
    for (const auto& in : instruments)
    {
        name20 (inst, in.name);
        inst.u16 ((unsigned) bagIndex);
        for (const auto& z : in.zones)
        {
            ibag.u16 ((unsigned) genIndex); ibag.u16 (0);
            ++bagIndex;
            for (const auto& g : z.gens)
            {
                igen.u16 ((unsigned) g.oper); igen.u16 ((unsigned) (std::uint16_t) (std::int16_t) g.amount);
                ++genIndex;
            }
        }
    }
    name20 (inst, "EOI");
    inst.u16 ((unsigned) bagIndex);
    ibag.u16 ((unsigned) genIndex); ibag.u16 (0);
    for (int i = 0; i < 10; ++i) imod.u8 (0);
    igen.u32 (0);
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        const auto& s = samples[i];
        name20 (shdr, s.name);
        shdr.u32 (starts[i]); shdr.u32 (starts[i] + (std::uint32_t) s.pcm.size());
        shdr.u32 (starts[i] + (std::uint32_t) s.loopStart); shdr.u32 (starts[i] + (std::uint32_t) s.loopEnd);
        shdr.u32 ((std::uint32_t) s.rate); shdr.u8 ((unsigned) s.pitch); shdr.u8 ((unsigned) (std::uint8_t) (std::int8_t) s.correction);
        shdr.u16 (0); shdr.u16 (1);
    }
    name20 (shdr, "EOS");
    for (int i = 0; i < 26; ++i) shdr.u8 (0);
    Bytes ifil;
    ifil.u16 (2); ifil.u16 (1);
    std::vector<std::uint8_t> inam { 'L', 'a', 'b', 0 };
    std::vector<std::uint8_t> isng { 'E', 'M', 'U', '8', '0', '0', '0', 0 };
    return riffList ("RIFF", "sfbk", { riffList ("LIST", "INFO", { riffChunk ("ifil", ifil.b), riffChunk ("isng", isng), riffChunk ("INAM", inam) }),
                                       riffList ("LIST", "sdta", { riffChunk ("smpl", smpl.b) }),
                                       riffList ("LIST", "pdta", { riffChunk ("phdr", phdr.b), riffChunk ("pbag", pbag.b), riffChunk ("pmod", pmod.b),
                                                                   riffChunk ("pgen", pgen.b), riffChunk ("inst", inst.b), riffChunk ("ibag", ibag.b),
                                                                   riffChunk ("imod", imod.b), riffChunk ("igen", igen.b), riffChunk ("shdr", shdr.b) }) });
}

std::vector<std::int16_t> tone (int frames, double step, int amplitude)
{
    std::vector<std::int16_t> v ((std::size_t) frames);
    for (int i = 0; i < frames; ++i)
        v[(std::size_t) i] = (std::int16_t) (std::sin (i * step) * amplitude);
    return v;
}

// SoundFont generator numbers (SoundFont 2.04 §8.1.2)
enum : int
{
    gFc = 8, gQ = 9, gModEnvToPitch = 7, gVibToPitch = 6, gModEnvToFc = 11, gPan = 17, gFreqVib = 24, gAttackMod = 26,
    gDecayMod = 28, gSustainMod = 29, gAttack = 34, gHold = 35, gDecay = 36, gSustain = 37, gRelease = 38, gInstrument = 41,
    gKeyRange = 43, gVelRange = 44, gAttenuation = 48, gCoarse = 51, gFine = 52, gSampleId = 53, gModes = 54, gExclusive = 57,
    gRoot = 58
};
int range (int lo, int hi) { return lo | hi << 8; }

// "Lab" (also written by LYNX_190SX_WRITE=<folder> for the FL session, REA_rodada190sx.md §1.3): instrument "Inst" with
// a global zone (attack 0.5 s, release 1 s, a 261.6 Hz low-pass with 12 dB of Q) and three zones; presets "Lab Keys"
// (0:0) and "Upper" (1:5, its preset zone limited to keys 60-127)
std::vector<std::uint8_t> labFont()
{
    SfInstrument in { "Inst", {} };
    in.zones.push_back ({ { { gAttack, -1200 }, { gRelease, 0 }, { gFc, 6000 }, { gQ, 120 } } });
    in.zones.push_back ({ { { gKeyRange, range (0, 59) }, { gVelRange, range (0, 100) }, { gAttenuation, 60 }, { gPan, -250 },
                            { gDecay, -2400 }, { gSustain, 60 }, { gModEnvToFc, 2400 }, { gAttackMod, -12000 }, { gDecayMod, 0 },
                            { gCoarse, -1 }, { gFine, 7 }, { gExclusive, 5 }, { gModes, 1 }, { gRoot, 48 }, { gSampleId, 0 } } });
    in.zones.push_back ({ { { gKeyRange, range (60, 127) }, { gVibToPitch, 50 }, { gFreqVib, 0 }, { gModes, 3 }, { gSampleId, 1 } } });
    in.zones.push_back ({ { { gKeyRange, range (0, 59) }, { gVelRange, range (101, 127) }, { gModes, 1 }, { gRoot, 48 }, { gSampleId, 0 } } });
    std::vector<SfPreset> presets { { "Lab Keys", 0, 0, { { { { gInstrument, 0 } } } } },
                                    { "Upper", 1, 5, { { { { gKeyRange, range (60, 127) }, { gInstrument, 0 } } } } } };
    std::vector<SfSample> samples { { "a", tone (1000, 0.05, 12000), 100, 900, 44100, 60, 0 },
                                    { "b", tone (2000, 0.02, 9000), 200, 1800, 22050, 72, -3 } };
    return sf2 (presets, { in }, samples);
}

// ------------------------------------------------------------------------------------------------ gig fixtures
// GigaStudio's compression (test encoders, from the stated reconstruction rules): 16-bit mode 1 = second differences
// in bytes, 24-bit modes 3 / 5 = the 4-state predictor's residuals
std::vector<std::uint8_t> compress16 (const std::vector<std::int16_t>& pcm, int channels, bool rawFirstFrame)
{
    Bytes o;
    const std::size_t frames = pcm.size() / (std::size_t) channels;
    std::vector<std::int32_t> prev1 ((std::size_t) channels, 0), prev2 ((std::size_t) channels, 0); // y[-1], y[-2]
    for (std::size_t f0 = 0; f0 < frames; f0 += 2048)
    {
        const auto n = std::min<std::size_t> (2048, frames - f0);
        const int mode = rawFirstFrame && f0 == 0 ? 0 : 1;
        for (int c = 0; c < channels; ++c)
            o.u8 ((unsigned) mode);
        if (mode == 1)
            for (int c = 0; c < channels; ++c)
            {
                o.u16 ((unsigned) (std::uint16_t) (std::int16_t) prev1[(std::size_t) c]);
                o.u16 ((unsigned) (std::uint16_t) (std::int16_t) -(prev1[(std::size_t) c] - prev2[(std::size_t) c]));
            }
        for (std::size_t i = 0; i < n; ++i)
            for (int c = 0; c < channels; ++c)
            {
                const auto y = (std::int32_t) pcm[(f0 + i) * (std::size_t) channels + (std::size_t) c];
                if (mode == 0)
                    o.u16 ((unsigned) (std::uint16_t) (std::int16_t) y);
                else
                    o.u8 ((unsigned) (std::uint8_t) (std::int8_t) (y - 2 * prev1[(std::size_t) c] + prev2[(std::size_t) c]));
                prev2[(std::size_t) c] = prev1[(std::size_t) c];
                prev1[(std::size_t) c] = y;
            }
    }
    return o.b;
}

void s24 (Bytes& o, std::int32_t v) { o.u8 ((unsigned) (v & 0xFF)); o.u8 ((unsigned) ((v >> 8) & 0xFF)); o.u8 ((unsigned) ((v >> 16) & 0xFF)); }

std::vector<std::uint8_t> compress24 (const std::vector<std::int32_t>& pcm, int channels, int mode)
{
    Bytes o;
    const std::size_t frames = pcm.size() / (std::size_t) channels;
    std::vector<std::array<std::int32_t, 4>> hist ((std::size_t) channels, std::array<std::int32_t, 4> { 0, 0, 0, 0 }); // y-1 … y-4
    for (std::size_t f0 = 0; f0 < frames; f0 += 256)
    {
        const auto n = std::min<std::size_t> (256, frames - f0);
        for (int c = 0; c < channels; ++c)
            o.u8 ((unsigned) mode);
        for (int c = 0; c < channels; ++c)
        {
            const auto& h = hist[(std::size_t) c];
            s24 (o, h[0]); s24 (o, h[1]); s24 (o, -(h[0] - h[2])); s24 (o, h[0] - h[1] - h[2] + h[3]);
        }
        for (int c = 0; c < channels; ++c) // (24-bit stereo frames are planar)
        {
            auto h = hist[(std::size_t) c];
            for (std::size_t i = 0; i < n; ++i)
            {
                const auto y = pcm[(f0 + i) * (std::size_t) channels + (std::size_t) c];
                const auto x = -(y - 2 * h[0] + 2 * h[2] - h[3]);
                if (mode == 3) o.u16 ((unsigned) (std::uint16_t) (std::int16_t) x);
                else o.u8 ((unsigned) (std::uint8_t) (std::int8_t) x);
                h = { y, h[0], h[1], h[2] };
            }
            hist[(std::size_t) c] = h;
        }
    }
    return o.b;
}

std::vector<std::uint8_t> ewaWith (int releaseDecay)
{
    std::vector<std::uint8_t> b (148, 0);
    const std::int32_t inf = 0x7fffffff;
    std::memcpy (b.data() + 80, &inf, 4);
    b[38] = 0xE8; b[39] = 0x03; // sustain 1000 ‰
    b[128] = (std::uint8_t) releaseDecay;
    return riffChunk ("3ewa", b);
}

std::vector<std::uint8_t> waveOf (const std::vector<std::uint8_t>& data, int channels, int bits, bool compressed, const std::string& name)
{
    Bytes fmt;
    fmt.u16 (1); fmt.u16 ((unsigned) channels); fmt.u32 (44100); fmt.u32 (44100u * (unsigned) (channels * bits / 8));
    fmt.u16 ((unsigned) (channels * bits / 8)); fmt.u16 ((unsigned) bits);
    std::vector<std::vector<std::uint8_t>> kids { riffChunk ("fmt ", fmt.b), riffChunk ("data", data), formats190ii::info (name) };
    if (compressed)
        kids.push_back (riffChunk ("ewav", std::vector<std::uint8_t> (8, 0)));
    return riffList ("LIST", "wave", kids);
}

// "Switches": one region (keys 48-72) with a keyboard dimension of 3 zones over the instrument's switch keys
// `low`…`high` × a release trigger (decay 2); waves 0 (plain), 1 (compressed 16-bit mono), 2 (compressed 24-bit stereo)
std::vector<std::uint8_t> switchGig (int low, int high, const std::vector<std::uint8_t>& w1, const std::vector<std::uint8_t>& w2)
{
    std::vector<std::vector<std::uint8_t>> ewls;
    std::vector<std::uint32_t> waves;
    // dimension region index = keyswitch zone (2 bits, 3 zones) | release << 2
    for (int i = 0; i < 8; ++i)
    {
        ewls.push_back (formats190ii::ewl (formats190ii::wsmp (60, 0, 0, 10, 50), ewaWith (2)));
        waves.push_back ((std::uint32_t) ((i & 3) % 3));
    }
    const auto region = riffList ("LIST", "rgn2", { formats190ii::rgnh (48, 72, 0, 127, 0),
                                                    formats190ii::lnk ({ { 0x85, 2, 3 }, { 0x84, 1, 2 } }, waves), riffList ("LIST", "3prg", ewls) });
    std::vector<std::uint8_t> ewg (16416, 0);
    ewg[10] = (std::uint8_t) (low << 1);
    ewg[11] = (std::uint8_t) high;
    const auto ins = riffList ("LIST", "ins ", { riffChunk ("insh", std::vector<std::uint8_t> (12, 0)), formats190ii::info ("Switches"),
                                                 riffList ("LIST", "lart", { riffChunk ("3ewg", ewg) }), riffList ("LIST", "lrgn", { region }) });
    std::vector<std::uint8_t> plain (400);
    for (std::size_t i = 0; i < plain.size(); ++i)
        plain[i] = (std::uint8_t) (i * 5);
    const std::vector<std::vector<std::uint8_t>> pool { waveOf (plain, 1, 16, false, "p"), w1, w2 };
    Bytes ptbl;
    ptbl.u32 (8); ptbl.u32 ((std::uint32_t) pool.size());
    std::uint32_t at = 0;
    for (const auto& w : pool)
    {
        ptbl.u32 (0); ptbl.u32 (at);
        at += (std::uint32_t) w.size();
    }
    Bytes vers;
    vers.u16 (0); vers.u16 (3); vers.u16 (0); vers.u16 (0);
    return riffList ("RIFF", "DLS ", { riffChunk ("vers", vers.b), riffChunk ("ptbl", ptbl.b), riffList ("LIST", "lins", { ins }),
                                       riffList ("LIST", "wvpl", pool) });
}

// ------------------------------------------------------------------------------------------------ Kontakt fixtures
std::vector<std::uint8_t> withHeader (std::size_t header, const std::uint8_t magic[4], const std::string& xmlText)
{
    const auto z = lynx::zlibStored (std::vector<std::uint8_t> (xmlText.begin(), xmlText.end()));
    std::vector<std::uint8_t> f (header, 0);
    std::memcpy (f.data(), magic, 4);
    if (header == 170)
    {
        const auto n = (std::uint32_t) z.size();
        std::memcpy (f.data() + 4, &n, 4);
        f[8] = 0x00; f[9] = 0x01; // (0x0100, little-endian)
    }
    else
        f[4] = 0x24;
    f.insert (f.end(), z.begin(), z.end());
    return f;
}

std::string v (const std::string& name, const std::string& value) { return "<V name=\"" + name + "\" value=\"" + value + "\"/>"; }

// Kontakt 2 … 4.1: three groups (a round-robin sustain group with an AHDSR, a release-trigger group, a muted one) and four
// zones; the instrument has a script
std::vector<std::uint8_t> k2File()
{
    std::string x = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><K2_Container type=\"single_program\"><Programs>"
                    "<K2_Program index=\"0\" name=\"Lab Strings\" version=\"0.8\"><Parameters>" + v ("volume", "0.5") + v ("pan", "0")
                    + v ("tune", "0") + v ("transpose", "0") + v ("defaultKeyKeySwitch", "-1") + "</Parameters>"
                    "<Scripts><K2_Script index=\"0\"/></Scripts><Groups>";
    x += "<K2_Group index=\"0\" name=\"Sustain\"><Parameters>" + v ("volume", "1") + v ("pan", "0.2") + v ("tune", "0") + v ("keyTracking", "yes")
         + v ("releaseTrigger", "no") + v ("voiceGroup", "3") + "</Parameters><IntModulators><K2_IntMod><Parameters>" + v ("bypass", "no")
         + "</Parameters><Targets><Target><Parameters>" + v ("target", "volume") + v ("intensity", "1") + "</Parameters></Target></Targets>"
         "<Envelope type=\"ahdsr\"><Parameters>" + v ("attack", "10") + v ("hold", "0") + v ("decay", "500") + v ("sustain", "0.5")
         + v ("release", "300") + "</Parameters></Envelope></K2_IntMod></IntModulators><GroupStart><StartCriteria index=\"0\"><Parameters>"
         + v ("mode", "cycle_round_robin") + v ("cycleClass", "0") + "</Parameters></StartCriteria></GroupStart></K2_Group>";
    x += "<K2_Group index=\"1\" name=\"Rel\"><Parameters>" + v ("volume", "0.5") + v ("pan", "0") + v ("tune", "1") + v ("keyTracking", "no")
         + v ("releaseTrigger", "yes") + "</Parameters></K2_Group>";
    x += "<K2_Group index=\"2\" name=\"Off\"><Parameters>" + v ("volume", "1") + v ("pan", "0") + v ("tune", "0") + v ("muted", "yes") + "</Parameters></K2_Group>";
    x += "</Groups><Zones>";
    auto zone = [] (int group, int lo, int hi, int root, const std::string& tune, const std::string& file, const std::string& loops) {
        return "<K2_Zone index=\"0\" groupIdx=\"" + std::to_string (group) + "\"><Parameters>" + v ("lowKey", std::to_string (lo))
               + v ("highKey", std::to_string (hi)) + v ("lowVelocity", "1") + v ("highVelocity", "127") + v ("rootKey", std::to_string (root))
               + v ("zoneVolume", "1") + v ("zonePan", "0") + v ("zoneTune", tune) + v ("sampleStart", "10") + v ("sampleEnd", "0")
               + "</Parameters><Sample><Parameters>" + v ("file_ex2", file) + "</Parameters></Sample>" + loops + "</K2_Zone>";
    };
    const std::string loop = "<Loops><Loop index=\"0\"><Parameters>" + v ("mode", "until_end") + v ("loopStart", "100") + v ("loopLength", "400")
                             + v ("loopCount", "0") + v ("alternatingLoop", "no") + v ("loopTuning", "1") + v ("xfadeLength", "0") + "</Parameters></Loop></Loops>";
    x += zone (0, 36, 59, 48, "1.0594630943592953", "@d007SamplesF-0001005000a.wav", loop);
    x += zone (0, 36, 59, 48, "1", "@d007SamplesF-0001005000b.wav", "");
    x += zone (1, 36, 59, 48, "1", "@d007Samplesd007%0072elF-0001005000r.wav", "");
    x += zone (2, 60, 72, 66, "1", "@d007SamplesF-0001005000a.wav", "");
    x += "</Zones></K2_Program></Programs></K2_Container>";
    const std::uint8_t magic[4] { 0x12, 0x90, 0xA8, 0x7F };
    return withHeader (170, magic, x);
}

std::vector<std::uint8_t> k1File()
{
    std::string x = "<NiSS_Program index=\"0\" name=\"Old Keys\" version=\"0.50\"><Parameters>" + v ("masterVolume", "1") + v ("masterPan", "0.5")
                    + v ("masterTune", "1") + v ("transpose", "2") + "</Parameters><Groups><NiSS_Group index=\"7\" name=\"g\"><Parameters>"
                    + v ("volume", "1") + v ("pan", "0.75") + v ("tune", "1") + v ("keyTracking", "yes") + "</Parameters></NiSS_Group></Groups><Zones>"
                    "<NiSS_Zone index=\"0\" groupIdx=\"7\"><Parameters>" + v ("lowKey", "0") + v ("highKey", "127") + v ("lowVelocity", "1")
                    + v ("highVelocity", "127") + v ("rootKey", "60") + v ("zoneVolume", "0.5") + v ("zonePan", "0.5") + v ("zoneTune", "1")
                    + v ("sampleStart", "0") + v ("sampleEnd", "0") + "</Parameters><Sample><Parameters>" + v ("file", "Samples\\old.wav")
                    + "</Parameters></Sample><Loops><Loop index=\"0\"><Parameters>" + v ("mode", "until_release") + v ("loopStart", "5")
                    + v ("loopLength", "50") + "</Parameters></Loop></Loops></NiSS_Zone></Zones></NiSS_Program>";
    const std::uint8_t magic[4] { 0x5E, 0xE5, 0x6E, 0xB3 };
    return withHeader (36, magic, x);
}

// NI container pieces: a data chunk chain (each chunk nests the next; the last is the terminator), an item
std::vector<std::uint8_t> chain (const std::vector<std::pair<std::uint32_t, std::vector<std::uint8_t>>>& chunks, std::size_t at = 0)
{
    Bytes o;
    if (at == chunks.size())
    {
        Bytes body;
        body.str ("hsin"); body.u32 (1); body.u32 (1); body.u32 (1);
        o.u64 (8 + body.b.size());
        o.add (body.b);
        return o.b;
    }
    const auto inner = chain (chunks, at + 1);
    Bytes body;
    body.str ("hsin"); body.u32 (chunks[at].first); body.u32 (1);
    body.add (inner);
    body.add (chunks[at].second);
    o.u64 (8 + body.b.size());
    o.add (body.b);
    return o.b;
}

std::vector<std::uint8_t> item (const std::vector<std::uint8_t>& chainBytes)
{
    Bytes body;
    body.u32 (1); body.str ("hsin"); body.u32 (1); body.u32 (0);
    for (int i = 0; i < 16; ++i) body.u8 (0);
    body.add (chainBytes);
    body.u32 (1); body.u32 (0);
    Bytes o;
    o.u64 (8 + body.b.size());
    o.add (body.b);
    return o.b;
}

void utf16 (Bytes& o, const std::string& s)
{
    o.u32 ((std::uint32_t) s.size());
    for (const auto c : s)
        o.u16 ((unsigned) (unsigned char) c);
}

std::vector<std::uint8_t> structuredBody (int version, const std::vector<std::uint8_t>& pub, const std::vector<std::uint8_t>& kids)
{
    Bytes o;
    o.u8 (1); o.u16 ((unsigned) version); o.u32 (0);
    o.u32 ((std::uint32_t) pub.size()); o.add (pub);
    o.u32 ((std::uint32_t) kids.size()); o.add (kids);
    return o.b;
}

std::vector<std::uint8_t> object (int id, const std::vector<std::uint8_t>& body)
{
    Bytes o;
    o.u16 ((unsigned) id); o.u32 ((std::uint32_t) body.size()); o.add (body);
    return o.b;
}

// A Kontakt 5+ preset stream: groups "KS C1" (switch key 24), "KS C#1" (25), "Rel" (release trigger), zones on
// Samples/c.wav and Samples/d.wav, the program's default switch key 25, and a script object
std::vector<std::uint8_t> k5Preset (bool withScript)
{
    auto group = [] (const std::string& name, bool release, int switchKey) {
        Bytes pub;
        utf16 (pub, name);
        pub.f32 (1.0f); pub.f32 (0.0f); pub.f32 (1.0f);
        pub.u8 (1); pub.u8 (0); pub.u8 (release ? 1 : 0); pub.u8 (0);
        pub.u32 (0); pub.u16 (0xFFFF); pub.u32 ((std::uint32_t) -1); pub.u32 (0); pub.u8 (0); pub.u8 (0); pub.u32 (0);
        Bytes crit;
        if (switchKey >= 0)
        {
            crit.u8 (1);
            std::vector<std::uint8_t> e (34, 0);
            e[1] = 0x70; e[3] = 1; e[11] = (std::uint8_t) switchKey; e[13] = (std::uint8_t) switchKey;
            crit.add (e);
        }
        else
            crit.u8 (0);
        return structuredBody (0x9A, pub.b, object (0x38, crit.b));
    };
    auto zone = [] (int lowKey, int highKey, int root, float volume, int file, bool loop) {
        Bytes pub;
        pub.u32 (20); pub.u32 (0); pub.u32 (0xFFFFFFFFu);
        pub.u16 (1); pub.u16 (127); pub.u16 ((unsigned) lowKey); pub.u16 ((unsigned) highKey);
        for (int i = 0; i < 4; ++i) pub.u16 (0);
        pub.u16 ((unsigned) root); pub.f32 (volume); pub.f32 (0.0f); pub.f32 (2.0f);
        pub.u32 ((std::uint32_t) file); pub.u32 (2); pub.u32 (44100); pub.u8 (1); pub.u32 (1000); pub.u32 (0); pub.u32 (0); pub.f32 (1.0f);
        pub.u8 (0); pub.u32 (2000);
        Bytes loops;
        if (loop)
        {
            loops.u16 (1); loops.u16 (0x60); loops.u32 (2); loops.u32 (30); loops.u32 (300); loops.u32 (0); loops.u8 (0); loops.f32 (1.0f); loops.u32 (0);
        }
        else
            loops.u16 (0);
        return structuredBody (0x98, pub.b, object (0x39, loops.b));
    };
    Bytes groups;
    groups.u32 (3);
    groups.add (group ("KS C1", false, 24));
    groups.add (group ("KS C#1", false, 25));
    groups.add (group ("Rel", true, -1));
    Bytes zones;
    zones.u32 (3);
    zones.u32 (0); zones.add (zone (48, 60, 54, 1.0f, 0, true));
    zones.u32 (1); zones.add (zone (48, 60, 54, 0.5f, 1, false));
    zones.u32 (2); zones.add (zone (48, 60, 54, 1.0f, 1, false));
    Bytes kids;
    kids.add (object (0x33, groups.b));
    kids.add (object (0x34, zones.b));
    if (withScript)
        kids.add (object (0x06, structuredBody (0x10, std::vector<std::uint8_t> (8, 0), {})));
    Bytes pub;
    utf16 (pub, "Switch Strings");
    pub.u64 (0); pub.u8 (0); pub.f32 (1.0f); pub.f32 (0.0f); pub.f32 (1.0f);
    pub.u8 (1); pub.u8 (127); pub.u8 (0); pub.u8 (127); pub.u16 (25);
    for (int i = 0; i < 40; ++i) pub.u8 (0);
    // the file list (0x4B version 2): no special paths, then Samples/c.wav and Samples/d.wav
    Bytes files;
    files.u16 (2);
    files.u32 (0);
    files.u32 (2);
    for (const auto* n : { "c.wav", "d.wav" })
    {
        files.u32 (2);
        files.u8 (2); utf16 (files, "Samples");
        files.u8 (4); utf16 (files, n);
    }
    Bytes stream;
    stream.add (object (0x28, structuredBody (0xAF, pub.b, kids.b)));
    stream.add (object (0x4B, files.b));
    return stream.b;
}

// FastLZ level 1 with literal runs only (a valid stream any decoder must read)
std::vector<std::uint8_t> fastlzLiterals (const std::vector<std::uint8_t>& data)
{
    std::vector<std::uint8_t> o;
    for (std::size_t at = 0; at < data.size(); at += 32)
    {
        const auto n = std::min<std::size_t> (32, data.size() - at);
        o.push_back ((std::uint8_t) (n - 1));
        o.insert (o.end(), data.begin() + (std::ptrdiff_t) at, data.begin() + (std::ptrdiff_t) (at + n));
    }
    return o;
}

// The container: the authoring application (Kontakt), a sub-tree (FastLZ compressed or not) holding an item whose chain
// holds the preset data
std::vector<std::uint8_t> container (const std::vector<std::uint8_t>& preset, bool compressed, std::vector<std::pair<std::uint32_t, std::vector<std::uint8_t>>> extra = {})
{
    Bytes pd;
    pd.u32 (1); pd.u32 (1); pd.u32 (1); pd.u32 ((std::uint32_t) preset.size()); pd.u32 (0); pd.add (preset); pd.u32 (0); pd.u32 (0x8565620Du);
    const auto inner = item (chain ({ { 109, pd.b } }));
    Bytes sub;
    sub.u32 (1);
    if (compressed)
    {
        const auto packed = fastlzLiterals (inner);
        sub.u8 (1); sub.u32 ((std::uint32_t) inner.size()); sub.u32 ((std::uint32_t) packed.size()); sub.add (packed);
    }
    else
    {
        sub.u8 (0);
        sub.add (inner);
    }
    Bytes app;
    app.u32 (1); app.u8 (0); app.u32 (2); app.u32 (1); utf16 (app, "7.10.0");
    std::vector<std::pair<std::uint32_t, std::vector<std::uint8_t>>> chunks { { 101, app.b } };
    for (auto& e : extra)
        chunks.push_back (e);
    chunks.push_back ({ 115, sub.b });
    return item (chain (chunks));
}

lynx::dw::Program dwProgram (const std::vector<std::vector<std::uint8_t>>& states)
{
    const auto st = lynx::dw::parseState (states.front());
    return st && lynx::dw::playedProgram (*st) != nullptr ? *lynx::dw::playedProgram (*st) : lynx::dw::Program {};
}
} // namespace formats190sx

// ================================================================================================= SoundFont
TEST (formats190sx_soundfont_preset_as_directwave_program)
{
    using namespace lynx;
    formats190ii::Disk disk;
    disk.files["/sf/Lab.sf2"] = formats190sx::labFont();
    if (const char* out = std::getenv ("LYNX_190SX_WRITE")) // (the FL session's input, REA_rodada190sx.md §1.3)
    {
        std::ofstream f (std::string (out) + "/Lab.sf2", std::ios::binary);
        const auto& b = disk.files["/sf/Lab.sf2"];
        f.write ((const char*) b.data(), (std::streamsize) b.size());
    }
    const auto a = disk.access();
    CHECK (! msimport::handles ("sf2") && msimport::opensAsProgram ("SF2") && msimport::opensAsProgram ("sf3"));
    CHECK (msimport::instrumentNames ("/sf/Lab.sf2", a) == std::vector<std::string> ({ "000:000 Lab Keys", "001:005 Upper" }));
    msimport::Report r;
    const auto c = msimport::importFile ("/sf/Lab.sf2", a, r, 0);
    CHECK (c.has_value() && r.error.empty() && r.format == "SoundFont" && r.name == "Lab Keys" && r.instruments == 2);
    if (! c)
        return;
    CHECK (c->instrument == InstrumentKind::directwave && c->zones.size() == 3);
    const auto p = formats190sx::dwProgram ({ c->pluginState });
    CHECK (p.zones.size() == 3);
    if (p.zones.size() != 3)
        return;
    const auto& z = p.zones[0];
    // key / velocity ranges, the overriding root key, coarse −1 / fine +7, attenuation 60 cB × 0.4 = −2.4 dB, pan −25 %
    CHECK (z.lowKey == 0 && z.highKey == 59 && z.lowVel == 0 && z.highVel == 100 && z.root == 48);
    CHECK (z.coarse == -1 && z.fine == 7 && z.keyTrack == 100 && z.exclusiveGroup == 5);
    CHECK (std::fabs (z.gain - (float) std::pow (10.0, -2.4 / 20.0)) < 1e-4f && std::fabs (z.pan - 0.25f) < 1e-4f);
    // continuous loop → Forward over the sample's loop (end exclusive)
    CHECK (z.loopMode == 2 && z.loopA == 100 && z.loopB == 900 && z.frames == 1000 && z.bits == 16 && z.channels == 1);
    // the volume envelope (the global zone's attack / release, the zone's decay and sustain), DirectWave's laws
    auto seconds = [] (float vv) { return 10.0 * std::pow ((double) vv, 4.0) + 0.001; };
    CHECK (std::fabs (seconds (z.amp[0]) - 0.5) < 2e-3 && std::fabs (seconds (z.amp[1]) - 0.25) < 2e-3 && std::fabs (seconds (z.amp[3]) - 1.0) < 2e-3);
    CHECK (std::fabs (z.amp[2] * z.amp[2] - (float) std::pow (10.0, -60.0 / 200.0)) < 1e-3f);
    // the low-pass: 6000 cents = 261.6 Hz → (12·log2(261.6 / 440) + 60) / 127; Q 12 dB → two biquads at Q 10^(12/40)
    CHECK (z.filter[0].type == 1 && std::fabs (z.filter[0].cutoff - 51.0f / 127.0f) < 2e-3f);
    const double peak = std::pow (10.0, 12.0 / 40.0), q = std::sqrt ((peak * peak + std::sqrt (std::pow (peak, 4.0) - peak * peak)) / 2.0);
    CHECK (std::fabs (z.filter[0].res - (float) (1.01 - 0.70710677 / q)) < 1e-3f && z.filter[1].type == 0);
    // FL's three routes, then envelope 1 → filter 1 cutoff (+2400 cents of 12 700)
    CHECK (z.mods[0].src == 2 && z.mods[0].dst == 2 && z.mods[3].src == 9 && z.mods[3].dst == 7);
    CHECK (std::fabs (z.mods[3].amount - (float) (0.5 + 0.5 * std::cbrt (2400.0 / 12700.0))) < 1e-4f);
    // zone 2: the sample's own root (72) and correction (−3), until release → Sustained, vibrato → LFO 1 → pitch
    const auto& y = p.zones[1];
    CHECK (y.lowKey == 60 && y.highKey == 127 && y.root == 72 && y.coarse == 0 && y.fine == -3 && y.rate == 22050.0f);
    CHECK (y.loopMode == 3 && y.loopA == 200 && y.loopB == 1800);
    CHECK (y.mods[3].src == 11 && y.mods[3].dst == 1 && std::fabs (y.lfo[0].rate - (float) std::sqrt (8.176 / 20.0)) < 1e-3f);
    // zone 3 shares zone 1's sample: one WAV for both (2 written)
    CHECK (p.zones[2].lowVel == 101 && p.zones[2].path == z.path && disk.saved == 2);
    // the report lists what DirectWave has no control for
    CHECK (! r.skipped.empty());
    // the second preset: its preset zone's key range limits the instrument's zones (only zone 2 is left)
    msimport::Report r2;
    const auto c2 = msimport::importFile ("/sf/Lab.sf2", a, r2, 1);
    CHECK (c2.has_value() && r2.name == "Upper" && c2->zones.size() == 1);
    // the DirectWave editor's path: the program as a one-program state
    msimport::Report r3;
    auto prog = msimport::readProgram ("/sf/Lab.sf2", a, r3, 0);
    CHECK (prog.has_value());
    if (prog)
    {
        const auto state = msimport::programState (std::move (*prog), a, r3);
        const auto doc = state ? dw::readDoc (*state) : std::nullopt;
        CHECK (doc.has_value() && dw::programCount (*doc) == 1 && dw::program (*doc, 0).zones.size() == 3);
    }
    // not a SoundFont
    disk.files["/sf/bad.sf2"] = std::vector<std::uint8_t> (100, 7);
    msimport::Report r4;
    CHECK (! msimport::importFile ("/sf/bad.sf2", a, r4).has_value() && ! r4.error.empty());
    CHECK (msimport::instrumentNames ("/sf/bad.sf2", a).empty());
}

TEST (formats190sx_soundfont_laws)
{
    using namespace lynx::msimport::sf2;
    CHECK (std::fabs (hertzOfCents (6900.0) - 440.0) < 0.1);
    CHECK (std::fabs (secondsOfTimecents (-1200.0) - 0.5) < 1e-12);
    CHECK (resonanceValue (0.0) < 0.011 && resonanceValue (960.0) > 0.97 && resonanceValue (120.0) > resonanceValue (60.0));
}

// FL's shipped FL Studio Mobile SoundFont (run with LYNX_190SX_SF2=<file>; skipped otherwise): every preset imports with
// zones and samples
TEST (formats190sx_real_soundfont)
{
    using namespace lynx;
    const char* path = std::getenv ("LYNX_190SX_SF2");
    if (path == nullptr)
        return;
    formats190ii::Disk disk;
    std::ifstream f (path, std::ios::binary);
    disk.files["/r.sf2"] = std::vector<std::uint8_t> ((std::istreambuf_iterator<char> (f)), std::istreambuf_iterator<char>());
    const auto a = disk.access();
    const auto names = msimport::instrumentNames ("/r.sf2", a);
    CHECK (! names.empty());
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        msimport::Report r;
        const auto c = msimport::importFile ("/r.sf2", a, r, (int) i);
        CHECK (c.has_value() && ! c->zones.empty());
        std::printf ("  real sf2 preset %s: %d zones, %zu notes in the report\n", names[i].c_str(), r.zones, r.skipped.size());
    }
}

// ================================================================================================= DirectWave's LYNX record
namespace formats190sx
{
std::shared_ptr<const lynx::dw::ZoneSamples> constant (int frames, std::int16_t value)
{
    auto s = std::make_shared<lynx::dw::ZoneSamples>();
    s->bits = 16; s->channels = 1; s->frames = frames;
    std::vector<std::int16_t> d ((std::size_t) frames + 512, 0);
    for (int j = 0; j < frames; ++j)
        d[(std::size_t) j + 256] = value;
    s->i16.push_back (std::move (d));
    return s;
}

// the mean of the left channel over `blocks` blocks of 256 frames
double play (lynx::dw::Engine& e, int blocks)
{
    std::vector<float> buf (512);
    double sum = 0.0;
    for (int b = 0; b < blocks; ++b)
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        e.render (buf.data(), 256);
        for (int i = 0; i < 256; ++i)
            sum += buf[(std::size_t) (2 * i)];
    }
    return sum / (256.0 * blocks);
}
} // namespace formats190sx

TEST (formats190sx_directwave_release_samples_and_key_switches)
{
    using namespace lynx;
    // zone 0: a held tone (+), switch keys 24-25 (default 24); zone 1: (−) under switch key 26; zone 2: a release sample (+)
    dw::Program p;
    dw::Zone a;
    a.frames = 200000;
    a.lowKey = 36; // (the switch keys below the zones, as libraries map them)
    a.loopMode = 0;
    a.lynx = true; a.switchLow = 24; a.switchHigh = 25; a.switchDefault = -1;
    dw::Zone b = a;
    b.switchLow = 26; b.switchHigh = 26;
    dw::Zone rel;
    rel.frames = 200000;
    rel.lowKey = 36;
    rel.lynx = true; rel.trigger = 1; rel.releaseDecay = 0.5f;
    p.zones = { a, b, rel };
    // the record round-trips through the state document and FL's zone layout
    {
        dw::Doc doc = dw::freshDoc();
        dw::loadProgram (doc, 0, p);
        const auto bytes = dw::writeDoc (doc);
        auto again = dw::readDoc (bytes);
        CHECK (again.has_value());
        if (again)
        {
            const auto q = dw::program (*again, 0);
            CHECK (q.zones.size() == 3 && q.zones[1].lynx && q.zones[1].switchLow == 26 && q.zones[2].trigger == 1
                   && std::fabs (q.zones[2].releaseDecay - 0.5f) < 1e-6f && ! q.zones[0].embedded.size());
            // an edit keeps the record (setProgram rewrites only what changed)
            auto edited = q;
            edited.zones[1].root = 61;
            dw::setProgram (*again, 0, edited);
            const auto r = dw::program (*again, 0);
            CHECK (r.zones[1].root == 61 && r.zones[1].switchLow == 26 && r.zones[2].trigger == 1);
        }
    }
    const std::vector<std::shared_ptr<const dw::ZoneSamples>> s { formats190sx::constant (200000, 16000), formats190sx::constant (200000, -16000),
                                                                  formats190sx::constant (200000, 8000) };
    dw::Engine e;
    e.setSampleRate (44100.0);
    e.setProgram (p, s, {});
    // before any switch key: the lowest one (24) is current, zone 0 plays; the release sample waits for the note off
    e.noteOn (1, 60, 1.0, 1.0, 0.0, 0.0);
    CHECK (formats190sx::play (e, 4) > 0.1);
    e.noteOff (1);
    formats190sx::play (e, 2);
    const auto releaseLevel = formats190sx::play (e, 4); // (zone 0 released at once: only the release sample sounds)
    CHECK (releaseLevel > 0.05);
    // a switch key (26) changes the zone the next note plays; switch keys of no zone of theirs sound nothing
    e.reset();
    e.noteOn (2, 26, 1.0, 1.0, 0.0, 0.0);
    e.noteOff (2);
    formats190sx::play (e, 8);
    e.noteOn (3, 60, 1.0, 1.0, 0.0, 0.0);
    CHECK (formats190sx::play (e, 4) < -0.1);
    // the release decay: held 1 s at 0.5 / s, the release sample plays at half the level
    e.reset();
    e.noteOn (4, 24, 1.0, 1.0, 0.0, 0.0);
    e.noteOff (4);
    formats190sx::play (e, 8);
    e.noteOn (5, 60, 1.0, 1.0, 0.0, 0.0);
    formats190sx::play (e, 44100 / 256);
    e.noteOff (5);
    formats190sx::play (e, 2);
    const auto held = formats190sx::play (e, 4);
    CHECK (std::fabs (held / releaseLevel - 0.5) < 0.05);
    // held 2 s or more: no release sample at all
    e.reset();
    e.noteOn (6, 60, 1.0, 1.0, 0.0, 0.0);
    formats190sx::play (e, 2 * 44100 / 256 + 4);
    e.noteOff (6);
    formats190sx::play (e, 2);
    CHECK (std::fabs (formats190sx::play (e, 4)) < 1e-6);
    // a program without the record plays as before (no zone is skipped, nothing starts at a note off)
    dw::Program plain;
    dw::Zone pz;
    pz.frames = 200000;
    plain.zones = { pz, pz };
    dw::Engine f;
    f.setSampleRate (44100.0);
    f.setProgram (plain, { s[0], s[1] }, {});
    f.noteOn (1, 60, 1.0, 1.0, 0.0, 0.0);
    CHECK (std::fabs (formats190sx::play (f, 4)) < 1e-6); // (both zones: + and − cancel)
    f.noteOff (1);
    formats190sx::play (f, 2);
    CHECK (std::fabs (formats190sx::play (f, 4)) < 1e-6);
}

// ================================================================================================= .gig
TEST (formats190sx_gig_compression_worked_examples)
{
    using namespace lynx::msimport::gig;
    std::int64_t frames = 0;
    // 16-bit mono, mode 1: Y = 100, D = −5, stored +2 −2 0 → 107 112 117
    const std::vector<std::uint8_t> f16 { 0x01, 0x64, 0x00, 0xFB, 0xFF, 0x02, 0xFE, 0x00 };
    const auto o16 = decompress (f16.data(), f16.size(), 1, 16, 0, frames, 1 << 20);
    CHECK (frames == 3 && o16.size() == 6);
    if (o16.size() == 6)
        CHECK ((std::int16_t) (o16[0] | o16[1] << 8) == 107 && (std::int16_t) (o16[2] | o16[3] << 8) == 112 && (std::int16_t) (o16[4] | o16[5] << 8) == 117);
    // 24-bit, header P0 50, P1 35, P2 −30, P3 5, stored 10 −10 20 40 −30 −45 → 60 80 75 40 10 −5 (mode 5: bytes; mode 4: 12-bit pairs)
    auto header = [] (std::vector<std::uint8_t>& b) {
        for (const std::int32_t p : { 50, 35, -30, 5 })
        {
            b.push_back ((std::uint8_t) (p & 0xFF)); b.push_back ((std::uint8_t) ((p >> 8) & 0xFF)); b.push_back ((std::uint8_t) ((p >> 16) & 0xFF));
        }
    };
    std::vector<std::uint8_t> m5 { 0x05 };
    header (m5);
    for (const int x : { 10, -10, 20, 40, -30, -45 })
        m5.push_back ((std::uint8_t) (std::int8_t) x);
    std::vector<std::uint8_t> m4 { 0x04 };
    header (m4);
    for (const auto& pr : { std::pair<int, int> { 10, -10 }, { 20, 40 }, { -30, -45 } })
    {
        const unsigned a = (unsigned) pr.first & 0xFFF, b = (unsigned) pr.second & 0xFFF;
        m4.push_back ((std::uint8_t) (a & 0xFF)); m4.push_back ((std::uint8_t) ((a >> 8) | (b & 0xF) << 4)); m4.push_back ((std::uint8_t) (b >> 4));
    }
    for (const auto* stream : { &m5, &m4 })
    {
        const auto o = decompress (stream->data(), stream->size(), 1, 24, 0, frames, 1 << 20);
        CHECK (frames == 6 && o.size() == 18);
        const int want[6] { 60, 80, 75, 40, 10, -5 };
        for (int i = 0; i < 6 && o.size() == 18; ++i)
        {
            std::int32_t vv = o[(std::size_t) (3 * i)] | o[(std::size_t) (3 * i + 1)] << 8 | o[(std::size_t) (3 * i + 2)] << 16;
            if (vv & 0x800000) vv -= 0x1000000;
            CHECK (vv == want[i]);
        }
    }
    // an unknown mode is a damaged stream
    const std::vector<std::uint8_t> bad { 0x07, 0, 0, 0 };
    CHECK (decompress (bad.data(), bad.size(), 1, 16, 0, frames, 1 << 20).empty());
    CHECK (std::fabs (releaseDecayRate (0) - 2.69568) < 1e-4 && std::fabs (releaseDecayRate (8) - 0.01053) < 1e-6);
}

TEST (formats190sx_gig_compression_round_trips)
{
    using namespace lynx::msimport::gig;
    // 16-bit stereo: a raw first frame, then second-difference frames, a short last frame
    std::vector<std::int16_t> st (2 * 5000);
    for (int i = 0; i < 5000; ++i)
    {
        st[(std::size_t) (2 * i)] = (std::int16_t) (std::sin (i * 0.01) * 3000.0);
        st[(std::size_t) (2 * i + 1)] = (std::int16_t) (std::cos (i * 0.013) * 2000.0);
    }
    const auto packed = formats190sx::compress16 (st, 2, true);
    std::int64_t frames = 0;
    const auto out = decompress (packed.data(), packed.size(), 2, 16, 0, frames, 1 << 24);
    CHECK (frames == 5000 && out.size() == st.size() * 2 && std::memcmp (out.data(), st.data(), out.size()) == 0);
    // 24-bit stereo (planar frames), modes 3 and 5, a short last frame
    for (const int mode : { 3, 5 })
    {
        std::vector<std::int32_t> s24 (2 * 700);
        for (int i = 0; i < 700; ++i)
        {
            s24[(std::size_t) (2 * i)] = (std::int32_t) (std::sin (i * (mode == 3 ? 0.02 : 0.004)) * (mode == 3 ? 400000.0 : 3000.0));
            s24[(std::size_t) (2 * i + 1)] = (std::int32_t) (std::sin (i * 0.003) * 2000.0);
        }
        const auto p24 = formats190sx::compress24 (s24, 2, mode);
        const auto o24 = decompress (p24.data(), p24.size(), 2, 24, 0, frames, 1 << 24);
        CHECK (frames == 700 && o24.size() == 700 * 2 * 3);
        bool same = o24.size() == 700 * 2 * 3;
        for (std::size_t i = 0; same && i < s24.size(); ++i)
        {
            std::int32_t vv = o24[3 * i] | o24[3 * i + 1] << 8 | o24[3 * i + 2] << 16;
            if (vv & 0x800000) vv -= 0x1000000;
            same = vv == s24[i];
        }
        CHECK (same);
    }
}

TEST (formats190sx_gig_key_switches_release_triggers_compressed)
{
    using namespace lynx;
    // wave 1: compressed 16-bit mono (600 frames), wave 2: compressed 24-bit stereo (300 frames)
    const auto mono = formats190sx::tone (600, 0.03, 3000); // (its second differences fit mode 1's bytes from the start)
    std::vector<std::int32_t> st (600);
    for (std::size_t i = 0; i < st.size(); ++i)
        st[i] = (std::int32_t) (std::sin ((double) i * 0.01) * 2500.0);
    const auto w1 = formats190sx::waveOf (formats190sx::compress16 (mono, 1, false), 1, 16, true, "c16");
    const auto w2 = formats190sx::waveOf (formats190sx::compress24 (st, 2, 5), 2, 24, true, "c24");
    formats190ii::Disk disk;
    disk.files["/g/sw.gig"] = formats190sx::switchGig (24, 26, w1, w2);
    msimport::Report r;
    const auto c = msimport::importFile ("/g/sw.gig", disk.access(), r);
    CHECK (c.has_value() && r.error.empty());
    if (! c)
        return;
    const auto p = formats190sx::dwProgram ({ c->pluginState });
    // 3 key switch zones × (note, release): 6 zones; switch keys 24 / 25 / 26, default 24
    CHECK (p.zones.size() == 6);
    if (p.zones.size() != 6)
        return;
    for (int i = 0; i < 6; ++i)
    {
        const auto& z = p.zones[(std::size_t) i];
        const int sw = i % 3;
        CHECK (z.lynx && z.switchLow == 24 + sw && z.switchHigh == 24 + sw && z.switchDefault == 24 && z.trigger == (i >= 3 ? 1 : 0));
    }
    // release samples: no loop, the decay 2 → 0.674 / s; the note zones keep their loop (10 + 50)
    CHECK (p.zones[3].loopMode == 0 && std::fabs (p.zones[3].releaseDecay - 0.67392f) < 1e-4f && p.zones[0].loopMode == 2 && p.zones[0].loopB == 60);
    // the compressed waves decoded: 600 mono 16-bit frames, 300 stereo 24-bit frames (held as floats: bits 32)
    CHECK (p.zones[1].frames == 600 && p.zones[1].channels == 1 && p.zones[1].bits == 16);
    CHECK (p.zones[2].frames == 300 && p.zones[2].channels == 2 && p.zones[2].bits == 32);
    for (const auto& s : r.skipped)
        CHECK (s.find ("keyswitch") == std::string::npos && s.find ("release trigger") == std::string::npos && s.find ("compressed") == std::string::npos);
    // the decoded audio is the original
    const auto& wav = disk.files[c->zones[1].path];
    CHECK (wav.size() >= 44 + 1200 && std::memcmp (wav.data() + wav.size() - 1200, mono.data(), 1200) == 0);
    // a switch range shorter than the zones: zone 2 (key 26) is out of reach and reported; 6 keys over 3 zones: 2 each
    formats190ii::Disk d2;
    d2.files["/g/short.gig"] = formats190sx::switchGig (24, 25, w1, w2);
    msimport::Report r2;
    const auto c2 = msimport::importFile ("/g/short.gig", d2.access(), r2);
    CHECK (c2.has_value() && c2->zones.size() == 4);
    bool unreachable = false;
    for (const auto& s : r2.skipped)
        unreachable = unreachable || s.find ("no switch key reaches") != std::string::npos;
    CHECK (unreachable);
    formats190ii::Disk d3;
    d3.files["/g/wide.gig"] = formats190sx::switchGig (24, 29, w1, w2);
    msimport::Report r3;
    const auto c3 = msimport::importFile ("/g/wide.gig", d3.access(), r3);
    const auto p3 = c3 ? formats190sx::dwProgram ({ c3->pluginState }) : dw::Program {};
    CHECK (p3.zones.size() == 6 && p3.zones[0].switchHigh == 25 && p3.zones[1].switchLow == 26 && p3.zones[2].switchHigh == 29);
}

// ================================================================================================= Kontakt
TEST (formats190sx_kontakt2_xml_instrument)
{
    using namespace lynx;
    formats190ii::Disk disk;
    disk.files["/k/Lab.nki"] = formats190sx::k2File();
    disk.files["/k/Samples/a.wav"] = formats190ii::tinyWav (1000);
    disk.files["/k/Samples/b.wav"] = formats190ii::tinyWav (1000);
    disk.files["/k/Samples/rel/r.wav"] = formats190ii::tinyWav (500);
    CHECK (msimport::kontakt::detect (disk.files["/k/Lab.nki"].data(), disk.files["/k/Lab.nki"].size()) == msimport::kontakt::Kind::kontakt2);
    msimport::Report r;
    const auto c = msimport::importFile ("/k/Lab.nki", disk.access(), r);
    CHECK (c.has_value() && r.error.empty() && r.name == "Lab Strings");
    if (! c)
        return;
    const auto p = formats190sx::dwProgram ({ c->pluginState });
    // the muted group's zone is left out: 3 zones
    CHECK (p.zones.size() == 3);
    if (p.zones.size() != 3)
        return;
    const auto& z = p.zones[0];
    // volume 0.5 × 1 × 1 → −6 dB; group pan 0.2; zone tune 2^(1/12) → +1 semitone; root 48; sample start 10; the loop
    CHECK (z.lowKey == 36 && z.highKey == 59 && z.lowVel == 1 && z.root == 48 && z.coarse == 1 && z.fine == 0);
    CHECK (std::fabs (z.gain - 0.5f) < 1e-3f && std::fabs (z.pan - 0.6f) < 1e-4f && z.offset == 10 && z.keyTrack == 100);
    CHECK (z.loopMode == 2 && z.loopA == 100 && z.loopB == 500 && z.exclusiveGroup == 3);
    // the group's AHDSR (ms): attack 10, decay 500, sustain 0.5, release 300
    auto seconds = [] (float vv) { return 10.0 * std::pow ((double) vv, 4.0) + 0.001; };
    CHECK (std::fabs (seconds (z.amp[0]) - 0.010) < 1e-3 && std::fabs (seconds (z.amp[1]) - 0.5) < 2e-3 && std::fabs (seconds (z.amp[3]) - 0.3) < 2e-3);
    CHECK (std::fabs (z.amp[2] * z.amp[2] - 0.5f) < 1e-3f);
    // round robin: both sustain zones in a Cycle group; the release group → release samples (key tracking off)
    CHECK (z.altGroup == 1 && p.zones[1].altGroup == 1 && p.groups[1].mode == 1);
    CHECK (p.zones[2].lynx && p.zones[2].trigger == 1 && p.zones[2].keyTrack == 0 && p.zones[2].path == "/k/Samples/rel/r.wav");
    // the script and the muted group are in the report
    bool scripts = false, muted = false;
    for (const auto& s : r.skipped)
    {
        scripts = scripts || s.find ("scripts") != std::string::npos;
        muted = muted || s.find ("muted") != std::string::npos;
    }
    CHECK (scripts && muted);
    // samples missing: nothing to play, and the message says so
    formats190ii::Disk empty;
    empty.files["/k/Lab.nki"] = formats190sx::k2File();
    msimport::Report r2;
    CHECK (! msimport::importFile ("/k/Lab.nki", empty.access(), r2).has_value() && r2.error.find ("samples") != std::string::npos);
}

TEST (formats190sx_kontakt1_xml_instrument)
{
    using namespace lynx;
    formats190ii::Disk disk;
    disk.files["/old/Old.nki"] = formats190sx::k1File();
    disk.files["/old/Samples/old.wav"] = formats190ii::tinyWav (800);
    msimport::Report r;
    const auto c = msimport::importFile ("/old/Old.nki", disk.access(), r);
    CHECK (c.has_value() && r.name == "Old Keys");
    const auto p = c ? formats190sx::dwProgram ({ c->pluginState }) : lynx::dw::Program {};
    CHECK (p.zones.size() == 1);
    if (p.zones.size() == 1)
    {
        const auto& z = p.zones[0];
        // Kontakt 1 pans are 0 … 1 (group 0.75 → +0.5); transpose +2; until release → Sustained; volume 0.5
        CHECK (std::fabs (z.pan - 0.75f) < 1e-4f && z.coarse == 2 && z.loopMode == 3 && z.loopA == 5 && z.loopB == 55);
        CHECK (std::fabs (z.gain - 0.5f) < 1e-3f);
    }
}

TEST (formats190sx_kontakt_paths_and_fastlz)
{
    using namespace lynx::msimport::kontakt;
    bool lib = false;
    CHECK (decodeK2Path ("@d007SamplesF-0001005000a.wav") == "Samples/a.wav");
    CHECK (decodeK2Path ("@bd008Lib%0041d002x1F-0001005000s.wav") == "../LibA/x1/s.wav");
    CHECK (decodeK2Path ("@v002C:d001xf000000z.ncw") == "C:/x/z.ncw");
    CHECK (decodeK2Path ("@m005Lib01F-0001005000s.wav", &lib).empty() && lib);
    CHECK (decodeK2Path ("Samples\\plain.wav") == "Samples/plain.wav" && decodeK2Path ("@q").empty());
    // FastLZ level 1: "abc", a 3-byte match 3 back, a 12-byte match 1 back
    const std::vector<std::uint8_t> l1 { 0x02, 'a', 'b', 'c', 0x20, 0x02, 0xE0, 0x03, 0x00 };
    const auto d1 = fastlzDecode (l1.data(), l1.size(), 1 << 10);
    CHECK (d1.has_value() && std::string (d1->begin(), d1->end()) == "abcabc" + std::string (12, 'c'));
    // level 2: "xyz" then a 265-byte match 1 back (length bytes 255, 1)
    const std::vector<std::uint8_t> l2 { 0x22, 'x', 'y', 'z', 0xE0, 0xFF, 0x01, 0x00 };
    const auto d2 = fastlzDecode (l2.data(), l2.size(), 1 << 10);
    CHECK (d2.has_value() && d2->size() == 268 && (*d2)[267] == 'z' && (*d2)[2] == 'z' && (*d2)[0] == 'x');
    // a match before the start, a level that does not exist, too much output
    const std::vector<std::uint8_t> back { 0x00, 'a', 0x20, 0x05 };
    CHECK (! fastlzDecode (back.data(), back.size(), 1 << 10).has_value());
    const std::vector<std::uint8_t> level { 0xE0, 'a' };
    CHECK (! fastlzDecode (level.data(), level.size(), 1 << 10).has_value());
    CHECK (! fastlzDecode (l2.data(), l2.size(), 100).has_value());
}

TEST (formats190sx_kontakt5_container_instrument)
{
    using namespace lynx;
    for (const bool compressed : { false, true })
    {
        formats190ii::Disk disk;
        disk.files["/k5/Switch.nki"] = formats190sx::container (formats190sx::k5Preset (true), compressed);
        disk.files["/k5/Samples/c.wav"] = formats190ii::tinyWav (1000);
        disk.files["/k5/Samples/d.wav"] = formats190ii::tinyWav (1000);
        const auto& f = disk.files["/k5/Switch.nki"];
        CHECK (msimport::kontakt::detect (f.data(), f.size()) == msimport::kontakt::Kind::container);
        CHECK (! msimport::kontakt::protectedContainer (f.data(), f.size()));
        msimport::Report r;
        const auto c = msimport::importFile ("/k5/Switch.nki", disk.access(), r);
        CHECK (c.has_value() && r.error.empty() && r.name == "Switch Strings");
        if (! c)
            continue;
        const auto p = formats190sx::dwProgram ({ c->pluginState });
        CHECK (p.zones.size() == 3);
        if (p.zones.size() != 3)
            continue;
        // key-switched groups (24, 25; the program's default 25), the release group; zone tune 2.0 → +12 semitones
        CHECK (p.zones[0].switchLow == 24 && p.zones[0].switchHigh == 24 && p.zones[0].switchDefault == 25 && p.zones[1].switchLow == 25);
        CHECK (p.zones[2].trigger == 1 && p.zones[2].switchLow < 0 && p.zones[0].coarse == 12 && p.zones[0].root == 54);
        CHECK (p.zones[0].lowKey == 48 && p.zones[0].highKey == 60 && p.zones[0].offset == 20 && p.zones[0].path == "/k5/Samples/c.wav");
        // the until-release loop → Sustained; zone volume 0.5 → −6 dB
        CHECK (p.zones[0].loopMode == 3 && p.zones[0].loopA == 30 && p.zones[0].loopB == 330 && std::fabs (p.zones[1].gain - 0.5f) < 1e-3f);
        bool scripts = false;
        for (const auto& s : r.skipped)
            scripts = scripts || s.find ("scripts") != std::string::npos;
        CHECK (scripts);
    }
}

TEST (formats190sx_kontakt_protected_refused)
{
    using namespace lynx;
    formats190ii::Bytes enc;
    enc.u32 (1);
    for (int i = 0; i < 64; ++i) enc.u8 ((unsigned) (i * 37));
    formats190ii::Bytes auth;
    auth.u32 (1); auth.u32 (1); auth.u32 (1); auth.u32 (1);
    formats190sx::utf16 (auth, "PRODUCT-1");
    // (a) an encryption item, (b) a licensed library's product IDs without readable preset data, (c) a sub-tree that does
    // not decode
    const auto locked = formats190sx::container (formats190sx::k5Preset (false), true, { { 116, enc.b } });
    formats190ii::Bytes badSub;
    badSub.u32 (1); badSub.u8 (1); badSub.u32 (5000); badSub.u32 (8);
    for (int i = 0; i < 8; ++i) badSub.u8 (0xE7);
    formats190ii::Bytes app;
    app.u32 (1); app.u8 (0); app.u32 (2); app.u32 (1); formats190sx::utf16 (app, "7");
    const auto licensed = formats190sx::item (formats190sx::chain ({ { 101, app.b }, { 106, auth.b }, { 115, badSub.b } }));
    const auto undecodable = formats190sx::item (formats190sx::chain ({ { 101, app.b }, { 115, badSub.b } }));
    for (const auto* f : { &locked, &licensed, &undecodable })
    {
        CHECK (msimport::kontakt::protectedContainer (f->data(), f->size()));
        formats190ii::Disk disk;
        disk.files["/p/lib.nki"] = *f;
        msimport::Report r;
        CHECK (! msimport::importFile ("/p/lib.nki", disk.access(), r).has_value() && r.error.find ("protected") != std::string::npos);
    }
}

TEST (formats190sx_malformed_files_do_not_crash)
{
    using namespace lynx;
    std::uint32_t seed = 1908;
    auto next = [&seed] { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
    const std::vector<std::pair<std::string, std::vector<std::uint8_t>>> bases {
        { "/m/a.sf2", formats190sx::labFont() }, { "/m/a.nki", formats190sx::k2File() }, { "/m/b.nki", formats190sx::container (formats190sx::k5Preset (true), true) },
        { "/m/c.nki", formats190sx::k1File() },
        { "/m/a.gig", formats190sx::switchGig (24, 26, formats190sx::waveOf (formats190sx::compress16 (formats190sx::tone (3000, 0.02, 4000), 1, false), 1, 16, true, "x"),
                                               formats190sx::waveOf (formats190sx::compress24 (std::vector<std::int32_t> (600, 7), 2, 3), 2, 24, true, "y")) } };
    int imported = 0;
    for (const auto& [path, base] : bases)
        for (int round = 0; round < 250; ++round)
        {
            auto b = base;
            const int edits = 1 + (int) (next() % 8);
            for (int k = 0; k < edits && ! b.empty(); ++k)
                b[next() % b.size()] = (std::uint8_t) next();
            if (round % 5 == 4)
                b.resize (next() % (b.size() + 1));
            formats190ii::Disk disk;
            disk.files[path] = b;
            disk.files["/m/Samples/a.wav"] = formats190ii::tinyWav (100);
            disk.files["/m/Samples/c.wav"] = formats190ii::tinyWav (100);
            msimport::Report r;
            const auto c = msimport::importFile (path, disk.access(), r);
            imported += c.has_value() ? 1 : 0;
            CHECK (! c || c->zones.size() < 10000);
        }
    CHECK (imported > 0);
}

TEST (formats190sx_sfz_release_and_switches_in_directwave)
{
    using namespace lynx;
    const auto parsed = sfz::parse ("<global> sw_lokey=24 sw_hikey=25 sw_default=25\n"
                                    "<region> sample=a.wav key=60 sw_last=24\n<region> sample=b.wav key=60 sw_last=25\n"
                                    "<region> sample=r.wav key=60 trigger=release loop_mode=loop_continuous\n<region> sample=p.wav key=62\n");
    const auto p = dw::programFromSfz (parsed, "/s", [] (const std::string& path) { return path; });
    CHECK (p.zones.size() == 4);
    if (p.zones.size() == 4)
    {
        CHECK (p.zones[0].lynx && p.zones[0].switchLow == 24 && p.zones[0].switchHigh == 24 && p.zones[0].switchDefault == 25);
        CHECK (p.zones[1].switchLow == 25 && p.zones[1].trigger == 0);
        CHECK (p.zones[2].lynx && p.zones[2].trigger == 1 && p.zones[2].loopMode == 0 && p.zones[2].switchLow < 0);
        CHECK (! p.zones[3].lynx);
    }
}

