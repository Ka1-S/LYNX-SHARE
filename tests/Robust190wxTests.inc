// Round 190wx (0.1.35 robustness batch 7, audit W5): a bad file or plugin never crashes, hangs, fills the disk or eats the
// RAM. The repro files of /mnt/e/lynx-work/190ww/CRASHES.md run in tools/fuzz/robust190wx.sh (capped); these are the
// core rules the fixes rest on, with small inputs made here.

#include "core/PluginScanPolicy.h"
#include "core/SafeLimits.h"
#include "core/Sfz.h"
#include "core/XmlLite.h"

TEST (robust190wx_json_depth_scan_ignores_strings)
{
    using namespace lynx::saferead;
    const std::string flat = R"({"a":[1,2,{"b":"[[[[[[[[[[[["}]})";
    CHECK (jsonNestingDepth (flat.data(), flat.size()) == 3);
    std::string deep (100000, '[');
    CHECK (jsonNestingDepth (deep.data(), deep.size()) > maxNesting); // (stops counting past the limit)
    const std::string escaped = R"(["\"[[[[", {"x": "\\"}])";
    CHECK (jsonNestingDepth (escaped.data(), escaped.size()) == 2);
}

namespace
{
// the scan as rounds 190wx and 190yb wrote it, character by character: the faster one has to give its answers
int nestingDepthByCharacter (const std::string& text, int stopAt)
{
    int depth = 0, deepest = 0;
    char quote = 0;
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        const char c = text[i];
        if (quote != 0)
        {
            if (c == '\\')
                ++i;
            else if (c == quote)
                quote = 0;
            continue;
        }
        if (c == '"' || c == '\'')
            quote = c;
        else if (c == '[' || c == '{')
        {
            if (++depth > deepest && (deepest = depth) >= stopAt)
                return stopAt;
        }
        else if ((c == ']' || c == '}') && depth > 0)
            --depth;
    }
    return deepest;
}
} // namespace

TEST (json192d_nesting_scan_answers_as_the_plain_one)
{
    using lynx::saferead::jsonNestingDepth;
    int differences = 0;
    const auto compare = [&] (const std::string& text) {
        const std::vector<char> exact (text.begin(), text.end()); // (its own block: a sanitizer sees a read past the end)
        for (const int stopAt : { 1, 3, lynx::saferead::maxNesting + 1 })
            differences += jsonNestingDepth (exact.data(), exact.size(), stopAt) != nestingDepthByCharacter (text, stopAt);
    };
    // cut off at every place: inside a string, right after a backslash, between brackets, in a run of blanks
    const std::string project = "{\n  \"name\": \"a [b] {c} \\\" ] \\\\\",\n  'single': 'it\\'s \"[[\"',\n  \"notes\": [\n        [\n          7680,\n"
                                "          0.75\n        ],\n        [ -1e30, \"\\u005b\", {} ]\n  ],\n  \"path\": \"C:\\\\\"\n}\n";
    for (std::size_t n = 0; n <= project.size(); ++n)
    {
        compare (project.substr (0, n));
        compare (project.substr (n));
        for (const char c : { '"', '\'', '\\', '[', ']', '{', '}', '\0', '\xff' }) // and damaged at every place
        {
            auto damaged = project;
            damaged.insert (n, 1, c);
            compare (damaged);
            if (n < project.size())
                (damaged = project)[n] = c, compare (damaged);
        }
    }
    std::mt19937 random (192);
    for (const std::string alphabet : { "\"'\\[]{}", "\"'\\[]{}      0123,:\n", "[{ ", "\\\"[ " })
        for (int k = 0; k < 20000; ++k)
        {
            std::string text (random() % 90, ' ');
            for (auto& c : text)
                c = random() % 40 == 0 ? (char) (random() & 0xFF) : alphabet[random() % alphabet.size()];
            compare (text);
        }
    CHECK (differences == 0);
}

TEST (robust190wx_damaged_mark_and_size_helpers)
{
    using namespace lynx::saferead;
    CHECK (isDamaged (damaged ("elements nested too deep")));
    CHECK (isDamaged ("Couldn't open x: " + damaged ("y")));
    CHECK (! isDamaged ("file not found"));
    std::uint64_t out = 0;
    CHECK (! mulOk<std::uint64_t> (1ull << 40, 1ull << 40, out));
    CHECK (mulOk<std::uint64_t> (1000, 1000, out) && out == 1000000);
    // a header claiming 2^32 items of 16 bytes in a 1 kB file: 64 fit
    CHECK (clampToFile (1ull << 32, 1024, 16) == 64);
    CHECK (clampToFile (10, 1024, 16) == 10);
    CHECK (clampToFile (1ull << 32, 1ull << 40, 1, 500) == 500);
}

TEST (robust190wx_xml_nesting_and_recursion_guard)
{
    // G-1 / L-8 class: 100,000 nested elements are refused as damaged, not walked by recursive readers
    std::string deep;
    for (int i = 0; i < 100000; ++i)
        deep += "<a>";
    lynx::xml::Document doc;
    std::string error;
    CHECK (! doc.parse (deep, &error));
    CHECK (lynx::saferead::isDamaged (error));
    // a real document nests far less than the limit
    std::string fine;
    for (int i = 0; i < 200; ++i)
        fine += "<a>";
    for (int i = 0; i < 200; ++i)
        fine += "</a>";
    lynx::xml::Document ok;
    CHECK (ok.parse (fine, &error));
    // the guard counts per thread and gives the depth back
    {
        lynx::saferead::RecursionGuard outer;
        CHECK (! outer.tooDeep());
    }
}

TEST (robust190wx_sfz_include_cycle_and_define_bomb_are_refused)
{
    using namespace lynx;
    // L-6 class: a file including itself ends, as damaged or with nothing read, never in a loop
    const auto self = [] (const std::string&) -> std::optional<std::string> { return std::string ("#include \"me.sfz\"\n<region> sample=a.wav\n"); };
    const auto cycle = sfz::parse ("#include \"me.sfz\"\n", self);
    CHECK (cycle.regions.size() < 1000);
    // a #define that doubles itself 40 times: refused at the output budget (two-digit names: "$A1" would be expanded
    // inside the name "$A10" itself)
    const auto name = [] (int i) { return std::string ("$A") + (i < 10 ? "0" : "") + std::to_string (i); };
    std::string bomb = "#define $A00 xx\n";
    for (int i = 1; i <= 40; ++i)
        bomb += "#define " + name (i) + " " + name (i - 1) + name (i - 1) + "\n";
    bomb += "<region> sample=$A40.wav\n";
    const auto expanded = sfz::parse (bomb);
    CHECK (! expanded.damaged.empty());
    // an ordinary file still reads
    const auto plain = sfz::parse ("<group> lokey=1\n<region> sample=a.wav\n<region> sample=b.wav\n");
    CHECK (plain.damaged.empty() && plain.regions.size() == 2);
}

TEST (robust190wx_scan_waits_while_the_child_shows_a_window)
{
    using namespace lynx::scanpolicy;
    // C13: the parent sees the window itself (the child's report can be blocked by the plugin): never killed while it shows
    ChildWatch box;
    for (int t = 0; t <= 2 * busyCapMs; t += 500)
        box.windowSeen (t, true);
    CHECK (box.waitingForWindow());
    CHECK (! box.expired (2 * busyCapMs));
    // the user answered it at 10 min: the limits run again from then (sits still: stallMs later it ends)
    box.windowSeen (2 * busyCapMs + 500, false);
    CHECK (! box.waitingForWindow());
    CHECK (! box.expired (2 * busyCapMs + stallMs - 1));
    CHECK (box.expired (2 * busyCapMs + stallMs));
    // no window and no sign of work: the old 30 s rule
    ChildWatch quiet;
    quiet.windowSeen (500, false);
    CHECK (quiet.expired (baseTimeoutMs));
}

TEST (robust190wx_json_from_files_goes_through_safejson)
{
    // G-1 / L-8: juce::JSON::parse recurses once per level; files, the clipboard and the network are parsed through
    // engine/SafeJson.h, which refuses a text nested past saferead::maxNesting first. Only tests and checks may call it.
    namespace fs = std::filesystem;
    // (from the repository root, as scripts/run-tests.sh runs; __FILE__ is relative to the build folder: "../tests/…")
    auto src = fs::path ("src");
    if (! fs::is_directory (src))
        src = fs::path (__FILE__).parent_path().parent_path() / "src";
    CHECK (fs::is_directory (src)); // (a lint that finds no sources must not pass quietly)
    if (! fs::is_directory (src))
        return;
    std::vector<std::string> offenders;
    for (const auto& entry : fs::recursive_directory_iterator (src))
    {
        if (! entry.is_regular_file())
            continue;
        const auto name = entry.path().filename().string();
        const auto ext = entry.path().extension().string();
        if (ext != ".cpp" && ext != ".h" && ext != ".inc")
            continue;
        if (name == "SafeJson.h" || name == "Main.cpp" || name.find ("Check") != std::string::npos || name.find ("Shot") != std::string::npos
            || name.find ("Test.cpp") != std::string::npos)
            continue;
        std::ifstream in (entry.path());
        const std::string text ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
        if (text.find ("juce::JSON::parse") != std::string::npos)
            offenders.push_back (name);
    }
    CHECK (offenders.empty());
    for (const auto& o : offenders)
        std::printf ("  juce::JSON::parse outside engine/SafeJson.h: %s\n", o.c_str());
}

#include "core/ApexLimiter.h"
#include "core/FlpExport.h"
#include "core/FruityDynamics.h"
#include "flp/Flp.h"

TEST (robust190wx_flp_export_keeps_the_master_apex_limiter_as_fruity_limiter)
{
    // W5 G-flpExport gap 2: the Master's Apex Limiter (the demos' last stage, +5 dB into a -1.1 dB ceiling) was left out,
    // so the export played up to its gain quieter in FL and in LYNX (Sunrise -3.3 dB). It goes as FL's Fruity Limiter with
    // its gain, ceiling, attack and release.
    using namespace lynx;
    auto song = Song::makeDefault();
    auto apexSlot = makeEffectSlot (EffectKind::apexLimiter);
    apexSlot.params[(std::size_t) apex::pGain] = 5.0f / 30.0f;
    apexSlot.params[(std::size_t) apex::pCeiling] = (30.0f - 1.1f) / 30.0f;
    song.mixer[0].effects.push_back (apexSlot);
    flpexport::Options options;
    flpexport::Report report;
    const auto bytes = flpexport::exportFlp (song, options, report);
    const auto project = flp::parseProject (bytes);
    const flp::MixerInsert::Slot* limiter = nullptr;
    for (const auto& insert : project.mixer)
        if (insert.index == 0)
            for (const auto& slot : insert.slots)
                if (slot.plugin == "Fruity Limiter")
                    limiter = &slot;
    CHECK (limiter != nullptr);
    if (limiter == nullptr)
        return;
    const auto state = fldyn::parseLimiter (limiter->state);
    CHECK (state.has_value());
    if (! state)
        return;
    const auto db = [] (double g) { return 20.0 * std::log10 (g); };
    const auto gain = (std::pow (7.0, state->p[0] / 1000.0) - 1.0) / 6.0, ceiling = (std::pow (3.0, state->p[2] / 1000.0) - 1.0) / 2.0;
    CHECK (std::abs (db (gain) - 5.0) < 0.05);
    CHECK (std::abs (db (ceiling) + 1.1) < 0.05);
    CHECK (state->exactCeiling);
    for (const auto& line : report.dropped)
        CHECK (line.find ("Apex Limiter") == std::string::npos);
}

#include "core/Mp3Decoder.h"
#include "core/Mp3Encoder.h"

TEST (robust190wx_vbr_mp3_starting_quiet_reserves_what_it_decodes)
{
    // W6-L-2 (field crash 6e571509 on 0.1.34): the decoder sized its output from the FIRST frame's bitrate. A VBR file
    // starts its silence at 32 kbps, so a 40-minute mix reserved 4.25 GB and LYNX ended in bad_alloc. Here: 2 s of
    // silence at 32 kbps, then 20 s of noise at 320 kbps (the old estimate: 10× what decodes).
    using namespace lynx;
    std::vector<std::uint8_t> bytes;
    for (const auto& [kbps, seconds, loud] : { std::tuple { 32, 2, false }, std::tuple { 320, 20, true } })
    {
        Mp3Encoder encoder;
        std::string error;
        CHECK (encoder.open (44100, 44100, 2, kbps, error));
        std::vector<std::uint8_t> part;
        std::vector<float> l (44100), r (44100);
        std::uint32_t seed = 12345;
        for (int s = 0; s < seconds; ++s)
        {
            for (std::size_t i = 0; i < l.size(); ++i)
            {
                seed = seed * 1664525u + 1013904223u;
                l[i] = loud ? 0.4f * ((float) (seed >> 8) / 16777216.0f - 0.5f) : 0.0f;
                r[i] = -l[i];
            }
            CHECK (encoder.encode (l.data(), r.data(), (int) l.size(), part));
        }
        CHECK (encoder.finish (part));
        bytes.insert (bytes.end(), part.begin(), part.end());
    }
    mp3::Decoded decoded;
    CHECK (mp3::decode (bytes.data(), bytes.size(), decoded));
    CHECK (decoded.left.size() > (std::size_t) (21 * 44100));
    CHECK (decoded.left.capacity() <= decoded.left.size() + decoded.left.size() / 4);
    CHECK (decoded.right.capacity() <= decoded.right.size() + decoded.right.size() / 4);
    CHECK (! decoded.outOfMemory);
}

#include "core/Utf8Text.h"
#include "engine/RemoteJsonLimits.h"

namespace robust190wx
{
// W6-I-2: the hostile relay's control frame (badrelay.py): a "welcome" whose name is 256 overlong 'A's (0xC1 0x81)
inline std::string badWelcomeFrame (int n = 256)
{
    std::string name;
    for (int i = 0; i < n; ++i)
        name += "\xC1\x81";
    return R"({"type":"welcome","peer":2,"peers":[1,2],"name":")" + name + R"("})";
}
} // namespace robust190wx

TEST (robust190wx_utf8_check_and_repair_on_the_bad_relay_frame)
{
    using namespace lynx::utf8text;
    const auto bad = robust190wx::badWelcomeFrame();
    CHECK (! valid (bad));
    CHECK (! lynx::remote_json::canonicalUtf8 (bad)); // LiveSessionManager::handleEvent drops it before JSON
    const auto fixed = repaired (bad);
    CHECK (valid (fixed));
    // every one of the 512 bad bytes became U+FFFD (3 bytes); the JSON around them is untouched
    CHECK (fixed.size() == bad.size() - 512 + 512 * 3);
    CHECK (fixed.rfind (R"({"type":"welcome","peer":2,"peers":[1,2],"name":")", 0) == 0);
    // the edges: valid text passes as it is; truncated, surrogate, past-U+10FFFF and overlong forms do not
    for (const std::string ok : { std::string(), std::string ("plain"), std::string ("Can\xC3\xA7\xC3\xA3o \xE4\xBE\x8B \xF0\x9F\x8E\xB5") })
        CHECK (valid (ok) && repaired (ok) == ok);
    for (const std::string no : { std::string ("\xC3"), std::string ("\xE0\x80\xAF"), std::string ("\xED\xA0\x80"), std::string ("\xF4\x90\x80\x80"),
                                  std::string ("\xF8\x88\x80\x80\x80"), std::string ("\x80"), std::string ("\xC0\xAF") })
        CHECK (! valid (no) && valid (repaired (no)));
}

TEST (robust190wx_no_unbounded_fromutf8_on_outside_bytes)
{
    // W6-I-2: juce::String::fromUTF8 (ptr) with no length overflows the heap on invalid UTF-8. Product code converts
    // through lynx::utf8text::toJuce (engine/SafeText.h); `python3 tools/safe_fromutf8.py` rewrites what a merge brings.
    namespace fs = std::filesystem;
    // (from the repository root, as scripts/run-tests.sh runs; __FILE__ is relative to the build folder: "../tests/…")
    auto src = fs::path ("src");
    if (! fs::is_directory (src))
        src = fs::path (__FILE__).parent_path().parent_path() / "src";
    CHECK (fs::is_directory (src)); // (a lint that finds no sources must not pass quietly)
    if (! fs::is_directory (src))
        return;
    std::vector<std::string> offenders;
    const std::string call = "juce::String::fromUTF8";
    for (const auto& entry : fs::recursive_directory_iterator (src))
    {
        if (! entry.is_regular_file())
            continue;
        const auto name = entry.path().filename().string();
        const auto ext = entry.path().extension().string();
        if ((ext != ".cpp" && ext != ".h" && ext != ".inc") || name == "Utf8Text.h" || name == "SafeText.h" || name == "I18n.cpp")
            continue;
        const bool product = ext != ".inc" && name.find ("Test") == std::string::npos && name.find ("Check") == std::string::npos
                             && name.find ("Shot") == std::string::npos && name.find ("Wf") == std::string::npos;
        std::ifstream in (entry.path());
        const std::string text ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
        for (auto at = text.find (call); at != std::string::npos; at = text.find (call, at + 1))
        {
            auto i = text.find ('(', at + call.size());
            if (i == std::string::npos)
                break;
            int depth = 1;
            bool comma = false;
            std::size_t j = i + 1;
            for (; j < text.size() && depth > 0; ++j)
            {
                const char c = text[j];
                if (c == '(' || c == '[' || c == '{')
                    ++depth;
                else if (c == ')' || c == ']' || c == '}')
                    --depth;
                else if (c == ',' && depth == 1)
                    comma = true;
            }
            if (comma)
                continue;
            auto arg = text.substr (i + 1, j - i - 2);
            while (! arg.empty() && std::isspace ((unsigned char) arg.back()))
                arg.pop_back();
            const bool literal = ! arg.empty() && arg.find_first_not_of (" \t\r\n") != std::string::npos && arg[arg.find_first_not_of (" \t\r\n")] == '"' && arg.back() == '"';
            const bool cstr = arg.size() > 8 && arg.compare (arg.size() - 8, 8, ".c_str()") == 0;
            if (cstr || (product && ! literal))
                offenders.push_back (name + ": " + arg.substr (0, 60));
        }
    }
    // and juce::String (X.c_str()) in product code (UTF-8 read as Latin-1), but for LYNX's own damaged() texts and
    // Package.cpp's wide name (the allowed list of tools/safe_fromutf8.py)
    const std::string plain = "juce::String (";
    for (const auto& entry : fs::recursive_directory_iterator (src))
    {
        const auto name = entry.path().filename().string();
        const auto ext = entry.path().extension().string();
        if (! entry.is_regular_file() || (ext != ".cpp" && ext != ".h") || name.find ("Test") != std::string::npos
            || name.find ("Check") != std::string::npos || name.find ("Shot") != std::string::npos || name.find ("Wf") != std::string::npos)
            continue;
        std::ifstream in (entry.path());
        const std::string text ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
        for (auto at = text.find (plain); at != std::string::npos; at = text.find (plain, at + 1))
        {
            int depth = 1;
            std::size_t j = at + plain.size();
            for (; j < text.size() && depth > 0; ++j)
                depth += text[j] == '(' ? 1 : text[j] == ')' ? -1 : 0;
            const auto arg = text.substr (at + plain.size(), j - at - plain.size() - 1);
            if (arg.size() > 8 && arg.compare (arg.size() - 8, 8, ".c_str()") == 0 && arg.rfind ("saferead::damaged (", 0) != 0 && arg != "name.c_str()")
                offenders.push_back (name + ": juce::String (" + arg.substr (0, 60) + ")");
        }
    }
    CHECK (offenders.empty());
    for (const auto& o : offenders)
        std::printf ("  unbounded fromUTF8 / Latin-1 String: %s\n", o.c_str());
    // the relay's text frames: LiveLink closes on one that is not UTF-8 (every transport: WinHTTP, curl's WebSockets and,
    // since round 195o, LYNX's own WebSocket over curl's connection), the session checks again
    const auto link = i18ntest::readFile ("src/engine/LiveLink.cpp");
    std::size_t uses = 0;
    for (auto at = link.find ("! textIsUtf8 (message)"); at != std::string::npos; at = link.find ("! textIsUtf8 (message)", at + 1))
        ++uses;
    CHECK (uses == 3);
    const auto live = i18ntest::readFile ("src/engine/LiveSessions.cpp");
    const auto handle = live.find ("void LiveSessionManager::handleEvent (const livelink::Event& e)");
    const auto guard = live.find ("if (! remote_json::canonicalUtf8 (e.text))", handle);
    const auto parse = live.find ("lynx::safejson::parse (str (e.text))", handle);
    CHECK (handle != std::string::npos && guard < parse && parse != std::string::npos);
    CHECK (live.find ("juce::String str (const std::string& s) { return lynx::utf8text::toJuce (s); }") != std::string::npos);
    // W6-I-1: every opened session frame goes through frameMessage (canonical UTF-8, then the depth-checked parse)
    const auto frame = live.find ("void LiveSessionManager::handleFrame (int from, std::vector<std::uint8_t> payload)");
    const auto frameEnd = live.find ("\n}\n", frame);
    CHECK (frame != std::string::npos && live.find ("frameMessage (type, plain->data() + 1, plain->size() - 1)", frame) < frameEnd);
    const auto reader = live.find ("juce::var LiveSessionManager::frameMessage (");
    const auto readerEnd = live.find ("\n}\n", reader);
    const auto utf8 = live.find ("! remote_json::canonicalUtf8 (text)", reader);
    const auto parsed = live.find ("lynx::safejson::parse (utf8text::toJuce (text))", reader);
    CHECK (reader != std::string::npos && utf8 < parsed && parsed < readerEnd);
}
