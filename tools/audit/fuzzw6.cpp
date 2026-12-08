// fuzzw6: a small in-process mutation fuzzer for LYNX's JUCE-free text / blob readers that no earlier fuzz covered
// (audit 0.1.35 W6, round 190wy, L-fuzz). Built with -fsanitize=address,undefined against lynx_core (ideally the ASan
// build's liblynx_core.a). No libFuzzer here (GCC only), so the loop is ours: seeds -> mutations (bit / byte flips,
// insert / erase / duplicate ranges, splice of two seeds, dictionary tokens, numbers made huge / negative), each input
// run through the target; an ASan / UBSan report or a time-out keeps the input that did it.
//
// usage: fuzzw6 <target> <seconds> <out dir> [seed files...]   (fuzzw6 --list)
// output: <out>/<target>.summary (inputs, exceptions by type, slowest input), <out>/crash-<target>-<pid>.bin
//         (the input of an ASan / UBSan abort, written by the death callback), <out>/slow-<target>-<n>.bin (> 2 s)
#include "core/UpdateCheck.h"
#include "core/Preferences.h"
#include "core/KeyMap.h"
#include "core/ControlSurface.h"
#include "core/Templates.h"
#include "core/PluginDbFolder.h"
#include "core/FlPluginDb.h"
#include "core/TakeRecording.h"

#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <random>
#include <string>
#include <typeinfo>
#include <unistd.h>
#include <vector>

extern "C" void __sanitizer_set_death_callback (void (*) (void));

namespace
{
using Bytes = std::vector<std::uint8_t>;
std::string outDir, targetName;
const Bytes* current = nullptr;

void writeFile (const std::string& path, const Bytes& b)
{
    std::ofstream f (path, std::ios::binary);
    f.write (reinterpret_cast<const char*> (b.data()), (std::streamsize) b.size());
}
void onDeath()
{
    if (current != nullptr)
        writeFile (outDir + "/crash-" + targetName + "-" + std::to_string (getpid()) + ".bin", *current);
}
void onAlarm (int)
{
    onDeath();
    const char msg[] = "fuzzw6: input took > 10 s (hang); input kept\n";
    (void) ! write (2, msg, sizeof (msg) - 1);
    _exit (77);
}

std::string str (const Bytes& b) { return std::string (b.begin(), b.end()); }

std::map<std::string, std::function<void (const Bytes&)>> targets()
{
    using namespace lynx;
    std::map<std::string, std::function<void (const Bytes&)>> t;
    t["update.releases"] = [] (const Bytes& b) { std::string e; (void) update::parseReleases (str (b), &e); };
    t["update.version"] = [] (const Bytes& b) { (void) update::parseVersion (str (b)); };
    t["update.settings"] = [] (const Bytes& b) { (void) update::parseSettings (str (b)); };
    t["update.installing"] = [] (const Bytes& b) { (void) update::parseInstalling (str (b)); };
    t["update.appimagenote"] = [] (const Bytes& b) { (void) update::parseAppImageNote (str (b)); };
    t["prefs.keyvalues"] = [] (const Bytes& b) { (void) prefs::parseKeyValues (str (b)); (void) prefs::decodeSettingsPath (str (b)); };
    t["prefs.midi"] = [] (const Bytes& b) { (void) prefs::MidiPrefs::fromText (str (b)); };
    t["prefs.favourites"] = [] (const Bytes& b) { (void) prefs::parseFavourites (str (b)); (void) prefs::parsePluginNames (str (b)); };
    t["keys.json"] = [] (const Bytes& b) { keys::KeyMap m; std::vector<std::string> e; (void) m.loadJson (str (b), &e); };
    t["keys.chord"] = [] (const Bytes& b) { (void) keys::parseChord (str (b)); };
    t["keys.scr"] = [] (const Bytes& b) { std::array<keys::TypingKey, 47> k {}; (void) keys::typingpiano::parseScr (str (b), k); };
    t["surface.fl"] = [] (const Bytes& b) { (void) surface::parseFlControlSurface (b); (void) surface::parseFlDashboard (b); };
    t["templates"] = [] (const Bytes& b) { (void) TemplateChoice::parse (str (b)); (void) parseStartupProject (str (b)); };
    t["plugindb.entry"] = [] (const Bytes& b) { plugindb::Entry e; (void) plugindb::parseEntry (str (b), e); };
    t["fldb.nfo"] = [] (const Bytes& b) { (void) parseFlPluginNfo (str (b), "x.nfo"); };
    t["fldb.cache"] = [] (const Bytes& b) { (void) FlPluginDbCache::parse (std::string_view (reinterpret_cast<const char*> (b.data()), b.size())); };
    t["takes.journal"] = [] (const Bytes& b) { takes::Journal j; (void) takes::parseJournal (str (b), j); };
    t["takes.wav"] = [] (const Bytes& b) {
        const auto p = outDir + "/.take-" + std::to_string (getpid()) + ".wav";
        writeFile (p, b);
        std::vector<std::vector<float>> ch; double sr = 0;
        (void) takes::readWav (p, ch, &sr);
    };
    return t;
}

const char* dict[] = { "{", "}", "[", "]", "\"", ":", ",", "=", "\n", "\r\n", "\\u0000", "\\", "null", "true", "-1",
                       "4294967295", "18446744073709551615", "1e308", "-1e308", "NaN", "\"tag_name\"", "\"assets\"",
                       "\"prerelease\"", "\"draft\"", "\"browser_download_url\"", "\"size\"", "v0.1.99-beta.1", "0.1.",
                       "automatic=", "skipped=", "version=", "Ctrl+", "Shift+", "Alt+", "+", "LOCK", "$keymap", "\xff\xfe",
                       "\xc3", "\xe2\x82", "RIFF", "WAVE", "fmt ", "data", "\xff\xff\xff\xff", "\0\0\0\0" };

Bytes mutate (std::mt19937_64& rng, const std::vector<Bytes>& seeds)
{
    auto pick = [&] (std::size_t n) { return n == 0 ? 0 : (std::size_t) (rng() % n); };
    Bytes b = seeds[pick (seeds.size())];
    const int rounds = 1 + (int) pick (8);
    for (int r = 0; r < rounds; ++r)
    {
        switch (pick (9))
        {
            case 0: if (! b.empty()) b[pick (b.size())] ^= (std::uint8_t) (1u << pick (8)); break;
            case 1: if (! b.empty()) b[pick (b.size())] = (std::uint8_t) rng(); break;
            case 2: { const auto at = pick (b.size() + 1); const auto n = 1 + pick (16); for (std::size_t i = 0; i < n; ++i) b.insert (b.begin() + (long) at, (std::uint8_t) rng()); break; }
            case 3: if (! b.empty()) { const auto at = pick (b.size()); const auto n = std::min (b.size() - at, 1 + pick (64)); b.erase (b.begin() + (long) at, b.begin() + (long) (at + n)); } break;
            case 4: if (! b.empty() && b.size() < (1u << 20)) { const auto at = pick (b.size()); const auto n = std::min (b.size() - at, 1 + pick (256)); Bytes copy (b.begin() + (long) at, b.begin() + (long) (at + n)); const int times = 1 + (int) pick (64); for (int i = 0; i < times; ++i) b.insert (b.begin() + (long) at, copy.begin(), copy.end()); } break;
            case 5: { const auto& o = seeds[pick (seeds.size())]; if (! o.empty()) { const auto from = pick (o.size()); b.resize (pick (b.size() + 1)); b.insert (b.end(), o.begin() + (long) from, o.end()); } break; }
            case 6: { const char* d = dict[pick (sizeof (dict) / sizeof (dict[0]))]; const auto len = d[0] == 0 ? 4 : std::strlen (d); b.insert (b.begin() + (long) pick (b.size() + 1), d, d + len); break; }
            case 7: if (! b.empty()) b.resize (pick (b.size())); break;
            case 8: { // a run of a number's digits made long
                const auto at = pick (b.size() + 1); const std::string digits (1 + pick (40), (char) ('0' + pick (10)));
                b.insert (b.begin() + (long) at, digits.begin(), digits.end()); break; }
        }
    }
    if (b.size() > (4u << 20))
        b.resize (4u << 20);
    return b;
}
} // namespace

int main (int argc, char** argv)
{
    auto all = targets();
    if (argc >= 2 && std::string (argv[1]) == "--list")
    {
        for (auto& [k, v] : all) std::printf ("%s\n", k.c_str());
        return 0;
    }
    if (argc < 4 || all.count (argv[1]) == 0)
    {
        std::fprintf (stderr, "usage: fuzzw6 <target> <seconds> <out dir> [seeds...]  (--list)\n");
        return 2;
    }
    targetName = argv[1];
    const double seconds = std::atof (argv[2]);
    outDir = argv[3];
    __sanitizer_set_death_callback (onDeath);
    std::signal (SIGALRM, onAlarm);
    std::vector<Bytes> seeds;
    for (int i = 4; i < argc; ++i)
    {
        std::ifstream f (argv[i], std::ios::binary);
        seeds.emplace_back ((std::istreambuf_iterator<char> (f)), std::istreambuf_iterator<char>());
    }
    if (seeds.empty())
        seeds.push_back ({});
    auto& fn = all[targetName];
    std::mt19937_64 rng ((std::uint64_t) getpid() * 2654435761u);
    std::map<std::string, long> exceptions;
    long n = 0, slow = 0;
    double slowest = 0;
    const auto start = std::chrono::steady_clock::now();
    auto elapsed = [&] { return std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count(); };
    // every seed as it is first
    for (std::size_t i = 0; i < seeds.size() + 1000000000; ++i)
    {
        if (elapsed() >= seconds)
            break;
        Bytes input = i < seeds.size() ? seeds[i] : mutate (rng, seeds);
        current = &input;
        alarm (10);
        const auto t0 = std::chrono::steady_clock::now();
        try { fn (input); }
        catch (const std::exception& e) { ++exceptions[typeid (e).name()]; if (exceptions[typeid (e).name()] == 1) writeFile (outDir + "/throw-" + targetName + "-" + typeid (e).name() + ".bin", input); }
        catch (...) { ++exceptions["(non-std)"]; }
        alarm (0);
        const auto dt = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        if (dt > slowest) slowest = dt;
        if (dt > 2.0 && slow < 5) writeFile (outDir + "/slow-" + targetName + "-" + std::to_string (++slow) + ".bin", input);
        current = nullptr;
        ++n;
    }
    std::ofstream s (outDir + "/" + targetName + ".summary");
    s << "target=" << targetName << "\ninputs=" << n << "\nseconds=" << elapsed() << "\nseeds=" << seeds.size()
      << "\nslowest_s=" << slowest << "\nslow_inputs=" << slow << "\n";
    for (auto& [k, v] : exceptions) s << "exception " << k << " " << v << "\n";
    std::printf ("%s: %ld inputs in %.0f s, slowest %.3f s, %zu exception types\n", targetName.c_str(), n, elapsed(), slowest, exceptions.size());
    return 0;
}
