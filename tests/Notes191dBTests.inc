// Round 191d sub-round B (0.1.35, NOTES-SWEEP B18): the optional reader clamps robust035_190wx left open. Each bound is
// shown on a small input made here; ordinary files are unchanged (the existing format tests and the corpus gate).

#include <chrono>

#include "core/Gzip.h"
#include "core/Inflate.h"
#include "core/ModuleImport.h"
#include "core/SafeLimits.h"
#include "core/ZipLite.h"

namespace notes191db
{
// 8321 bytes of XML (300 random elements), gzip -9 (one dynamic-Huffman block), made by python3 gzip.compress (mtime 0)
inline constexpr std::uint8_t gzipSet[] = {
    31,139,8,0,0,0,0,0,2,255,125,90,93,143,92,183,13,125,174,127,197,98,222,147,136,95,18,5,216,14,130,180,
    125,170,139,2,77,252,26,76,236,65,177,205,122,199,216,172,141,254,252,106,238,204,232,144,247,206,250,117,180,186,162,200,
    195,195,67,106,95,255,248,191,79,15,119,95,15,79,127,222,31,31,223,236,232,251,178,187,59,60,126,56,126,188,127,252,
    207,155,221,175,191,252,253,59,223,253,248,246,213,235,159,126,127,56,60,31,31,239,222,237,255,123,124,122,127,253,115,219,
    221,189,187,127,12,63,16,127,95,126,35,214,194,187,187,159,159,14,251,231,227,211,155,221,243,225,207,231,221,219,87,127,
    121,253,183,199,143,181,221,189,223,63,124,57,188,217,53,214,90,119,119,63,156,22,126,250,242,124,252,180,127,30,159,168,
    122,93,167,94,138,92,214,199,70,163,235,130,139,211,117,227,191,159,247,79,207,117,46,53,109,54,183,124,61,60,28,63,
    31,104,126,176,82,189,126,111,249,5,219,180,141,179,226,146,194,202,210,57,158,69,101,154,193,100,237,178,244,175,253,163,
    204,45,50,238,191,185,87,11,135,73,235,151,245,95,158,246,31,254,8,59,205,139,95,150,254,185,255,116,224,62,87,224,
    171,211,66,247,235,66,55,210,235,105,255,56,30,63,251,252,152,83,19,131,125,28,12,239,180,53,80,167,129,85,134,137,
    43,47,10,86,75,45,20,125,101,211,22,147,74,190,141,40,110,110,77,11,34,90,17,105,238,87,79,254,252,112,255,25,
    215,174,102,133,113,7,157,71,137,243,92,88,60,197,225,99,215,203,189,63,62,124,249,116,144,249,53,111,86,53,158,51,
    23,156,252,26,146,191,30,190,222,127,56,192,141,68,52,17,48,140,134,9,90,221,214,110,2,16,201,220,66,88,12,230,
    181,137,106,248,136,166,41,173,150,233,139,211,198,10,27,221,53,193,23,94,34,171,22,239,53,55,89,43,218,163,155,26,
    172,111,226,233,202,50,1,66,181,17,173,111,86,16,229,238,188,90,181,6,60,118,43,249,187,243,238,70,52,211,115,73,
    38,53,36,110,177,245,71,61,184,186,240,13,167,205,204,214,210,251,213,55,239,246,143,95,246,15,136,121,101,145,100,15,
    43,108,117,142,190,118,164,72,247,153,111,87,115,120,26,219,139,4,28,159,87,3,202,171,246,114,11,101,68,94,179,41,
    173,32,236,70,193,18,44,240,184,90,4,82,39,80,194,4,250,66,9,28,174,213,107,48,160,26,76,147,82,35,245,96,
    143,250,252,218,121,101,122,137,59,184,231,236,92,248,137,152,39,22,2,215,1,180,202,141,226,103,43,182,10,23,69,106,
    131,209,6,185,123,217,210,147,129,94,93,61,102,136,76,75,181,114,73,150,2,211,131,153,102,142,156,89,23,12,47,18,
    227,101,26,232,184,119,164,62,57,178,91,38,245,159,124,175,243,194,76,62,185,243,108,2,161,148,212,193,51,225,32,48,
    174,15,94,242,53,220,230,42,87,24,184,252,36,51,108,204,52,169,252,186,17,198,104,105,179,172,157,204,36,208,19,183,
    178,73,55,0,171,176,221,198,130,149,38,57,209,66,118,179,78,230,58,19,20,66,86,235,141,252,69,200,169,185,180,109,
    200,61,16,82,74,41,220,80,125,22,163,179,61,38,40,17,210,26,162,135,42,85,73,107,136,42,54,148,65,138,241,2,
    29,108,41,36,21,96,37,0,188,22,207,116,135,91,143,45,100,105,173,23,64,75,53,27,14,111,152,107,222,22,88,123,
    96,181,223,214,48,173,201,204,250,53,161,15,10,156,68,119,142,168,192,245,68,30,188,4,215,14,181,100,169,144,206,163,
    122,163,25,206,5,254,96,84,39,206,215,106,168,82,85,104,19,227,233,172,170,60,115,109,169,13,176,126,20,148,149,175,
    42,42,183,193,33,151,3,33,99,76,91,252,34,188,239,210,133,163,63,140,3,223,222,96,31,4,124,176,33,183,91,236,
    62,180,205,180,228,4,145,142,180,111,188,206,209,64,131,205,57,187,25,209,150,65,241,41,218,28,130,93,99,189,72,123,
    104,203,200,64,50,73,239,109,101,13,160,55,40,138,226,119,129,174,33,51,251,109,14,26,114,118,150,238,11,39,84,108,
    27,133,116,173,21,32,200,59,109,60,3,158,103,165,73,165,103,207,116,164,157,233,100,182,149,146,144,1,9,15,1,130,
    186,230,238,146,13,5,218,187,119,77,185,175,8,236,73,121,189,32,14,171,171,174,239,39,161,30,149,124,94,16,102,222,
    50,109,56,252,57,36,84,232,43,28,117,96,168,167,150,237,71,12,184,102,20,33,69,120,156,21,213,161,78,100,158,138,
    128,196,52,64,69,18,65,133,91,54,129,213,212,219,230,202,200,199,94,152,110,115,104,99,182,109,191,135,106,53,110,215,
    215,122,186,195,214,194,169,72,207,192,9,233,22,239,6,253,55,98,190,93,39,92,199,234,74,7,67,86,90,16,82,216,
    235,33,179,169,182,111,168,31,41,84,55,153,31,25,111,158,188,120,191,33,100,78,160,249,37,156,13,248,30,25,213,191,
    97,148,149,74,145,135,32,50,24,33,205,76,239,218,215,93,179,33,51,6,70,122,236,100,12,226,174,2,116,11,61,33,
    239,139,170,68,248,68,86,238,89,77,66,184,214,174,218,110,11,15,25,117,190,220,102,236,106,197,87,229,1,149,163,90,
    236,18,209,196,84,131,172,94,126,66,179,49,20,237,148,233,231,241,2,42,81,151,154,107,108,67,35,206,133,178,192,20,
    244,61,222,83,235,134,130,57,36,225,234,202,29,146,188,102,25,6,90,245,214,34,69,4,205,51,58,154,36,240,209,156,
    211,0,35,135,144,192,237,67,205,198,133,16,96,65,173,59,77,96,224,60,154,140,120,30,138,160,143,168,222,51,231,133,
    46,141,107,75,23,66,215,120,18,33,169,32,119,193,184,196,67,18,125,12,140,96,100,169,207,18,0,83,53,183,243,2,
    166,28,85,37,13,143,66,102,13,109,107,1,45,104,115,180,210,170,169,133,238,34,105,158,133,11,132,52,137,167,179,32,
    35,42,9,234,205,146,225,160,229,94,117,22,225,60,88,114,242,77,95,14,38,163,62,5,214,249,147,22,91,15,137,205,
    86,104,47,27,167,97,14,42,128,125,99,68,36,35,229,130,106,68,177,172,42,45,30,20,4,132,150,117,139,131,32,215,
    81,219,52,69,5,205,136,74,28,137,33,90,92,54,228,138,94,139,106,161,84,191,2,235,150,254,2,64,173,214,178,162,
    221,48,99,97,137,125,56,168,100,72,107,205,3,49,14,121,42,97,132,57,127,215,46,153,125,66,15,107,218,179,125,162,
    161,227,239,55,230,107,145,144,91,30,48,120,152,19,114,201,188,11,156,170,154,6,51,209,25,215,206,1,136,30,166,53,
    102,113,172,20,117,3,115,206,20,228,87,167,146,148,25,70,193,149,153,95,16,255,206,177,89,147,160,66,40,1,23,233,
    99,35,179,210,40,3,14,108,3,103,185,216,35,138,149,75,156,150,90,232,205,113,210,25,20,232,212,172,121,62,170,7,
    23,229,113,93,152,17,140,30,98,213,68,99,206,91,90,168,197,31,195,108,181,223,82,79,232,50,6,222,41,83,30,194,
    56,36,177,189,192,94,67,238,107,36,127,220,91,74,23,249,134,206,224,65,83,156,193,102,97,132,163,25,108,53,244,149,
    90,35,118,106,208,196,101,150,149,11,129,129,129,9,132,179,252,4,222,27,74,250,134,32,194,51,66,53,139,137,11,61,
    77,236,219,108,106,112,155,241,102,40,19,226,65,152,43,46,144,13,223,29,29,93,66,5,162,196,52,136,56,73,38,192,
    150,189,108,197,100,168,210,78,83,56,157,149,53,60,224,117,34,254,146,116,208,30,218,179,246,104,168,199,45,123,6,154,
    89,105,245,61,15,144,55,93,139,69,244,46,131,10,219,22,165,177,149,111,115,142,114,73,166,48,141,229,149,196,67,17,
    24,138,108,221,180,122,152,46,181,154,51,20,61,133,231,146,30,94,111,134,240,10,178,2,11,172,70,73,145,133,57,251,
    232,44,67,114,34,23,134,16,150,20,214,192,3,86,38,85,158,18,44,226,75,103,70,159,220,175,161,137,82,143,3,92,
    164,114,111,157,194,11,10,164,65,213,196,27,144,172,117,72,214,212,227,225,37,167,21,177,196,161,80,80,131,198,59,223,
    28,20,107,105,153,187,194,211,133,218,220,180,100,90,184,144,173,216,58,188,82,113,196,32,110,106,194,235,54,211,37,204,
    26,117,243,246,2,217,63,154,140,244,248,34,193,196,181,128,66,5,232,92,227,120,22,10,84,105,5,218,216,151,24,235,
    11,114,98,8,141,202,47,190,70,74,167,22,159,182,130,135,61,143,90,52,20,120,181,23,38,34,213,75,89,231,101,88,
    37,181,60,25,135,183,100,32,52,143,123,241,148,209,173,132,177,39,84,138,6,253,119,106,64,130,24,226,4,247,64,152,
    35,177,228,150,4,85,199,124,98,161,161,48,229,233,237,197,183,36,107,33,125,209,174,158,244,125,130,26,52,225,232,63,
    104,77,232,160,102,23,35,123,113,148,78,38,107,249,20,31,130,227,228,79,193,118,140,120,93,134,147,112,84,177,91,85,
    43,160,17,195,232,179,36,130,250,98,41,81,219,214,48,193,198,200,59,63,35,53,134,252,203,2,155,13,35,244,197,253,
    225,161,165,183,220,76,74,200,218,41,243,46,72,196,173,213,90,100,47,200,97,25,178,247,124,212,235,31,46,255,79,240,
    246,213,255,1,79,0,73,114,129,32,0,0,
};

// An IT file of `fileBytes` bytes: `samples` sample headers that all point at one "IMPS" header whose data is the rest of
// the file (flags `flags`, length `length` samples)
inline std::vector<std::uint8_t> itFile (std::size_t fileBytes, int samples, std::uint8_t flags, std::uint32_t length)
{
    std::vector<std::uint8_t> b (fileBytes, 0);
    const auto put16 = [&b] (std::size_t at, std::uint32_t v) { b[at] = (std::uint8_t) v; b[at + 1] = (std::uint8_t) (v >> 8); };
    const auto put32 = [&b, &put16] (std::size_t at, std::uint32_t v) { put16 (at, v & 0xFFFF); put16 (at + 2, v >> 16); };
    std::memcpy (b.data(), "IMPM", 4);
    put16 (0x20, 2);                                     // OrdNum
    put16 (0x22, 0);                                     // InsNum
    put16 (0x24, (std::uint32_t) samples);               // SmpNum
    const std::size_t table = 0xC0 + 2;                  // (after the order list)
    const std::size_t header = table + (std::size_t) samples * 4;
    for (int i = 0; i < samples; ++i)
        put32 (table + (std::size_t) i * 4, (std::uint32_t) header);
    std::memcpy (b.data() + header, "IMPS", 4);
    b[header + 0x12] = flags;
    put32 (header + 0x30, length);
    put32 (header + 0x48, (std::uint32_t) (header + 0x50));
    return b;
}
} // namespace notes191db

// (1) a gzip sniff inflates only the bytes it reads: the prefix of a dynamic-Huffman stream and of a stored one is the
// full output's start, also when the file is cut short after it (the whole set is never inflated)
TEST (notes191db_gzip_prefix_reads_only_the_start)
{
    using namespace lynx;
    const std::vector<std::uint8_t> packed (std::begin (notes191db::gzipSet), std::end (notes191db::gzipSet));
    const auto full = gzip::decompress (packed.data(), packed.size());
    CHECK (full.has_value() && full->size() == 8321);
    if (! full)
        return;
    for (const std::size_t n : { (std::size_t) 1, (std::size_t) 512, (std::size_t) 4000, (std::size_t) 8321, (std::size_t) 100000 })
    {
        const auto head = gzip::decompressPrefix (packed.data(), packed.size(), n);
        CHECK (head.has_value() && head->size() == std::min<std::size_t> (n, full->size()));
        CHECK (head && std::equal (head->begin(), head->end(), full->begin()));
    }
    // cut after a third: the full decompress fails, the 512-byte sniff still reads its start, and the set is known
    const std::vector<std::uint8_t> cut (packed.begin(), packed.begin() + (std::ptrdiff_t) (packed.size() / 3));
    CHECK (! gzip::decompress (cut.data(), cut.size()));
    const auto head = gzip::decompressPrefix (cut.data(), cut.size(), 512);
    CHECK (head && head->size() == 512 && std::equal (head->begin(), head->end(), full->begin()));
    CHECK (isAlsData (packed.data(), packed.size()) && isAlsData (cut.data(), cut.size()));
    // a stored (uncompressed) gzip of 3 MB: the prefix is its first bytes
    std::vector<std::uint8_t> big (3u << 20);
    for (std::size_t i = 0; i < big.size(); ++i)
        big[i] = (std::uint8_t) (i * 7 + (i >> 9));
    const auto stored = gzip::compressStored (big.data(), big.size());
    const auto bigHead = gzip::decompressPrefix (stored.data(), stored.size(), 70000); // (crosses a 65535-byte block)
    CHECK (bigHead && bigHead->size() == 70000 && std::equal (bigHead->begin(), bigHead->end(), big.begin()));
    // the zlib reader without the prefix mode is unchanged: past maxSize is still a failure
    CHECK (! gzip::decompress (stored.data(), stored.size(), 1u << 20));
    CHECK (! gzip::decompressPrefix (packed.data(), 10, 512)); // (not a gzip header)
}

// (2) a ZIP's names are found through an index built once: the first of equal names wins as before, case / '\' / "./"
// still match, and 20,000 lookups in a 20,000-entry archive take no time (they were O(n·m))
TEST (notes191db_zip_find_by_index)
{
    using namespace lynx;
    std::vector<zip::NewEntry> entries;
    for (int i = 0; i < 20000; ++i)
        entries.push_back ({ "Samples/Kit " + std::to_string (i) + ".wav", { (std::uint8_t) i } });
    entries.push_back ({ "Samples/Kit 7.wav", { 99 } }); // (a second entry of one name: the first one is found)
    const auto bytes = zip::write (entries);
    zip::Reader z;
    CHECK (z.open (bytes.data(), bytes.size()));
    CHECK (z.find ("Samples/Kit 7.wav") == 7);
    CHECK (z.find ("samples\\KIT 123.WAV") == 123);
    CHECK (z.find ("./Samples/Kit 19999.wav") == 19999);
    CHECK (z.find ("Samples/Kit 20000.wav") == -1);
    const auto started = std::chrono::steady_clock::now();
    int found = 0;
    for (int i = 0; i < 20000; ++i)
        found += z.find ("samples/kit " + std::to_string (i) + ".WAV") == i ? 1 : 0;
    CHECK (found == 20000);
    CHECK (std::chrono::steady_clock::now() - started < std::chrono::seconds (2));
    // reopened on another archive: the old names are gone
    const auto small = zip::write ({ { "a.txt", { 1 } } });
    CHECK (z.open (small.data(), small.size()) && z.find ("Samples/Kit 7.wav") == -1 && z.find ("A.TXT") == 0);
}

// (3) an IT file whose samples all point at one place counts each one in full: 255 × 8 MB is refused before libxmp
// decodes it; one sample of the same file, and an ordinary small module, pass
TEST (notes191db_it_shared_samples_bound)
{
    using namespace lynx;
    const auto bomb = notes191db::itFile (8u << 20, 255, 0x01 | 0x02, 0x0FFFFFFF); // (16-bit, uncompressed)
    CHECK (itSampleBytesBound (bomb.data(), bomb.size()) > maxModuleSampleBytes);
    ModuleImportOptions o;
    std::string error;
    CHECK (! importModule (bomb, o, &error) && error.find ("1 GB") != std::string::npos);
    const auto one = notes191db::itFile (8u << 20, 1, 0x01 | 0x02, 0x0FFFFFFF);
    CHECK (itSampleBytesBound (one.data(), one.size()) < (8u << 20));
    // compressed (IT 2.14): at most 8 samples per byte left, here 4 bytes a frame (16-bit stereo)
    const auto packed = notes191db::itFile (1u << 20, 1, 0x01 | 0x02 | 0x04 | 0x08, 0x0FFFFFFF);
    const auto left = (std::uint64_t) (1u << 20) - (0xC0 + 2 + 4 + 0x50);
    CHECK (itSampleBytesBound (packed.data(), packed.size()) == left * 8 * 4);
    // a sample flag off or a length of 1 counts nothing; not an IT file: 0
    CHECK (itSampleBytesBound (notes191db::itFile (4096, 3, 0x02, 1000).data(), 4096) == 0);
    std::vector<std::uint8_t> mod (4096, 0);
    CHECK (itSampleBytesBound (mod.data(), mod.size()) == 0);
}

// (4) a Live set's chain of 100 nested groups nests its rows at most saferead::maxTrackNest deep (each row one level
// deeper below that, as before)
TEST (notes191db_als_group_chain_nesting_clamped)
{
    using namespace lynx;
    using als175a::name;
    using als175a::v;
    std::string s = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Ableton MajorVersion=\"5\" MinorVersion=\"12.0_12402\" Creator=\"test\">\n<LiveSet><Tracks>";
    for (int k = 0; k < 100; ++k)
        s += "<GroupTrack Id=\"" + std::to_string (1000 + k) + "\">" + name ("G" + std::to_string (k)) + v ("Color", "14") +
             v ("TrackGroupId", k == 0 ? std::string ("-1") : std::to_string (999 + k)) + v ("TrackUnfolded", "true") + "<DeviceChain>" +
             als175a::mixer (2000 + k * 20, 1.0, 0.0, true) + "<AudioOutputRouting>" + v ("Target", k == 0 ? "AudioOut/Main" : "AudioOut/GroupTrack") +
             "</AudioOutputRouting><DeviceChain><Devices /></DeviceChain></DeviceChain></GroupTrack>";
    s += "</Tracks><MainTrack><DeviceChain>" + als175a::mixer (900, 1.0, 0.0, true) + "</DeviceChain></MainTrack><Scenes /></LiveSet>\n</Ableton>\n";
    std::string error;
    const auto song = importAls (als175a::bytesOf (s), als175a::options (nullptr), &error);
    CHECK (song.has_value());
    if (! song)
        return;
    CHECK (song->playlistTracks.size() == 100);
    int deepest = 0;
    for (const auto& t : song->playlistTracks)
        deepest = std::max (deepest, t.nest);
    CHECK (deepest == saferead::maxTrackNest);
    CHECK (song->playlistTracks.size() > 10 && song->playlistTracks[10].nest == 9 && song->playlistTracks[10].grouped);
}

// (5) a looped clip tries every pass for every note: 4096 passes × 60,000 notes outside the loop stops at the work
// budget (it ran 245 M tries); the notes before that still come in, each pass of them
TEST (notes191db_als_pass_note_budget)
{
    using namespace lynx;
    using als175a::v;
    std::string notes = "<MidiNoteEvent Time=\"0.25\" Duration=\"0.25\" Velocity=\"100\" OffVelocity=\"64\" IsEnabled=\"true\" />";
    for (int i = 0; i < 60000; ++i) // (past the loop's end: no pass plays them)
        notes += "<MidiNoteEvent Time=\"" + std::to_string (2.0 + i * 0.001) + "\" Duration=\"0.001\" Velocity=\"100\" OffVelocity=\"64\" IsEnabled=\"true\" />";
    const auto clip = "<MidiClip Id=\"0\" Time=\"0\">" + v ("CurrentStart", "0") + v ("CurrentEnd", "4096") + v ("Name", "Loop") +
                      als190ug::loop (0, 1, true) + "<Notes><KeyTracks><KeyTrack Id=\"0\"><Notes>" + notes + "</Notes>" + v ("MidiKey", "60") +
                      "</KeyTrack></KeyTracks></Notes></MidiClip>";
    std::string s = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Ableton MajorVersion=\"5\" MinorVersion=\"12.0_12402\" Creator=\"test\">\n<LiveSet><Tracks>";
    s += "<MidiTrack Id=\"10\">" + als175a::name ("Keys") + v ("TrackGroupId", "-1") + "<DeviceChain>" + als175a::mixer (100, 1.0, 0.0, true) +
         "<AudioOutputRouting>" + v ("Target", "AudioOut/Main") + "</AudioOutputRouting><MainSequencer><ClipTimeable><ArrangerAutomation><Events>" + clip +
         "</Events></ArrangerAutomation></ClipTimeable><ClipSlotList /></MainSequencer><DeviceChain><Devices /></DeviceChain></DeviceChain>" +
         "<AutomationEnvelopes><Envelopes /></AutomationEnvelopes></MidiTrack>";
    s += "</Tracks><MainTrack><DeviceChain>" + als175a::mixer (900, 1.0, 0.0, true) + "</DeviceChain></MainTrack><Scenes /></LiveSet>\n</Ableton>\n";
    const auto started = std::chrono::steady_clock::now();
    const auto song = als190ug::load (s);
    const auto seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - started).count();
    CHECK (song.has_value());
    if (! song)
        return;
    std::size_t most = 0;
    for (const auto& p : song->patterns)
        most = std::max (most, p.notes.size());
    CHECK (most == 4096); // (the note inside the loop, once per pass)
    CHECK (seconds < 30.0);
}
