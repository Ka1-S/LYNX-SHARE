// Round 190vi: issue #400 — on Windows an export to "…\Frau unterm Türschlitz durchschieben\Frau unterm Türschlitz
// durchschieben.wav" failed ("Export failed / … could not be written"): the WAV's extra data (loop, markers) was added by
// a std::fstream opened with the UTF-8 std::string path, which Windows reads in the ANSI code page — another file name.
// Every path in LYNX's own code now goes through core/Utf8Path.h (upath::fromUtf8 / toUtf8 / openFile).
//   1. The paths: Unicode names (ä ö ü ß é, CJK, an emoji) survive the round trip; on Windows they are UTF-16.
//   2. The fixed writers and readers in a Unicode folder: the WAV's extra data, Edison's WAV, FL's new-project names.
//   3. A static check (reads the sources; skipped when they are not next to the tests): no narrow file API on a path in
//      src/ — std::ifstream / ofstream / fstream of a std::string, fopen, std::filesystem::path from a std::string,
//      path.string(), Win32 "A" functions, the CRT's narrow file functions, audio libraries opened by a char* path,
//      UTF-8 bytes read as ASCII by juce::String / juce::File. Each exception is on the allow-list with its reason.
// --round190vitest (src/engine/UnicodePath190viTest.cpp) exports and saves every format into Unicode folders in the app.

#include "core/Utf8Path.h"

#include <regex>

namespace unicodepath190vi
{
// "Frau unterm Türschlitz durchschieben" (the report) with ß é, CJK and an emoji (outside the BMP: a surrogate pair)
inline const std::string& folderName()
{
    static const std::string s = "Frau unterm T\xC3\xBCrschlitz durchschieben \xC3\xA4\xC3\xB6\xC3\xBC \xC3\x9F \xC3\xA9 \xE4\xBE\x8B \xF0\x9F\x8E\xB5";
    return s;
}

struct Folder
{
    std::filesystem::path root, dir;
    Folder()
    {
        std::error_code ec;
        root = std::filesystem::temp_directory_path (ec) / ("lynx190vi-" + std::to_string (std::chrono::steady_clock::now().time_since_epoch().count()));
        dir = root / lynx::upath::fromUtf8 (folderName());
        std::filesystem::create_directories (dir, ec);
    }
    ~Folder()
    {
        std::error_code ec;
        std::filesystem::remove_all (root, ec);
    }
    std::string file (const std::string& name) const { return lynx::upath::toUtf8 (dir / lynx::upath::fromUtf8 (name)); }
};

inline std::string readAll (const std::string& utf8Path)
{
    std::ifstream in (lynx::upath::fromUtf8 (utf8Path), std::ios::binary);
    return std::string ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
}

// ---- the static check -----------------------------------------------------------------------------------------------
struct Finding
{
    std::string file;
    int line = 0;
    std::string rule, text;
};

// a source line without its string / char literals and its // comment
inline std::string codeOf (const std::string& line)
{
    std::string out;
    for (std::size_t i = 0; i < line.size(); ++i)
    {
        const auto c = line[i];
        if (c == '/' && i + 1 < line.size() && line[i + 1] == '/')
            break;
        if (c == '"' || c == '\'')
        {
            out += c;
            for (++i; i < line.size() && line[i] != c; ++i)
                if (line[i] == '\\')
                    ++i;
            out += c;
            continue;
        }
        out += c;
    }
    return out;
}

inline bool startsWith (const std::string& s, std::size_t at, const std::string& what) { return s.compare (at, what.size(), what) == 0; }

// The narrow-path uses in one source file (`text`, named `file` in the findings).
inline std::vector<Finding> narrowPathUses (const std::string& text, const std::string& file)
{
    struct Rule
    {
        const char* name;
        std::vector<const char*> triggers; // (the regex runs only on a line with one of these: std::regex is slow)
        std::regex re;
    };
    static const std::vector<Rule> rules = {
        { "fopen", { "open" }, std::regex (R"((^|[^\w])(std::|::)?(fopen|freopen|_fsopen|_open|_sopen|_popen|popen|opendir)\s*\()") },
        { "std::system", { "system" }, std::regex (R"(\bstd::system\s*\()") },
        { "win32 A", { "A (", "A(" }, std::regex (R"(\b(CreateFileA|LoadLibraryA|LoadLibraryExA|ShellExecuteA|ShellExecuteExA|CreateProcessA|FindFirstFileA|FindFirstFileExA|GetFileAttributesA|GetFileAttributesExA|SetFileAttributesA|MoveFileA|MoveFileExA|CopyFileA|DeleteFileA|CreateDirectoryA|RemoveDirectoryA|GetModuleFileNameA|SHGetFolderPathA|GetTempPathA|GetFullPathNameA|ReplaceFileA)\s*\()") },
        { "crt", { "_stat", "_access", "_mkdir", "_unlink", "_rmdir", "_chdir" }, std::regex (R"((^|[^\w.>])(_stat|_stat64|_access|_mkdir|_unlink|_rmdir|_chdir)\s*\()") },
        { "audio library by path", { "sf_open", "FLAC__", "ov_fopen", "op_open", "ope_", "Wavpack", "stb_vorbis", "tsf_load", "xmp_", "drwav", "drmp3", "drflac", "mpg123", "mp3dec" },
          std::regex (R"(\b(sf_open|FLAC__stream_encoder_init_file|FLAC__stream_encoder_init_ogg_file|FLAC__stream_decoder_init_file|FLAC__stream_decoder_init_ogg_file|ov_fopen|op_open_file|ope_encoder_create_file|WavpackOpenFileInput|stb_vorbis_open_filename|tsf_load_filename|xmp_load_module|xmp_test_module|drwav_init_file|drmp3_init_file|drflac_open_file|mpg123_open|mp3dec_load|mp3dec_ex_open)\s*\()") },
        { "u8path / char8_t cast", { "u8path", "char8_t" }, std::regex (R"((\bfs|std::filesystem)::u8path\s*\(|\(\s*const\s+char8_t\s*\*\s*\))") },
        { "filesystem::path from a string", { "::path" }, std::regex (R"((\bfs|std::filesystem)::path\s*(\w+\s*)?[({]\s*(?![)}]|upath::|"|const\b))") },
        { "UTF-8 read as ASCII", { "juce::File", "juce::String" }, std::regex (R"(juce::(File|String)\s*(\w+\s*)?[({]\s*[\w.>\-\[\]]+(\.|->)(c_str|data)\s*\(\))") },
    };
    static const std::regex pathString (R"(\.(generic_)?string\s*\(\s*\))");
    static const std::regex streamName (R"(std::(i|o)?fstream\s+(\w+))");
    static const std::regex wrapperDef (R"((\w+)\s*\(\s*const\s+std::string\s*&\s*\w+\s*\)\s*\{\s*return\s+upath::fromUtf8)");

    std::vector<Finding> found;
    const bool usesFilesystem = text.find ("<filesystem>") != std::string::npos;
    // the file's own one-line wrappers of upath::fromUtf8 (u8path, pathOf) count as the helper
    std::vector<std::string> helpers { "upath::", "lynx::upath::" };
    if (text.find ("return upath::fromUtf8") != std::string::npos)
        for (auto it = std::sregex_iterator (text.begin(), text.end(), wrapperDef); it != std::sregex_iterator(); ++it)
            helpers.push_back ((*it)[1].str() + " (");
    std::set<std::string> streams;
    if (text.find ("fstream") != std::string::npos)
        for (auto it = std::sregex_iterator (text.begin(), text.end(), streamName); it != std::sregex_iterator(); ++it)
            streams.insert ((*it)[2].str());
    const auto viaHelper = [&helpers] (const std::string& code, std::size_t at) {
        while (at < code.size() && (code[at] == ' ' || code[at] == '\t'))
            ++at;
        if (at >= code.size())
            return true; // (the argument is on the next line: judged there)
        for (const auto& h : helpers)
            if (startsWith (code, at, h))
                return true;
        return false;
    };

    std::istringstream in (text);
    std::string line;
    bool inComment = false;
    for (int n = 1; std::getline (in, line); ++n)
    {
        // (a /* */ block comment: skipped)
        if (inComment)
        {
            const auto end = line.find ("*/");
            if (end == std::string::npos)
                continue;
            line = line.substr (end + 2);
            inComment = false;
        }
        auto code = codeOf (line);
        if (const auto open = code.find ("/*"); open != std::string::npos)
        {
            const auto close = code.find ("*/", open + 2);
            if (close == std::string::npos)
            {
                inComment = true;
                code.resize (open);
            }
            else
                code.erase (open, close + 2 - open);
        }
        const auto add = [&] (const std::string& rule) {
            auto t = line;
            t.erase (0, t.find_first_not_of (" \t"));
            found.push_back ({ file, n, rule, t });
        };
        for (const auto& rule : rules)
            if (std::any_of (rule.triggers.begin(), rule.triggers.end(), [&code] (const char* t) { return code.find (t) != std::string::npos; })
                && std::regex_search (code, rule.re))
                add (rule.name);
        if (usesFilesystem && code.find ("string") != std::string::npos && std::regex_search (code, pathString))
            add ("path.string() (ANSI on Windows)");
        // a file stream made from or opened with something other than upath (a std::string path)
        for (const auto* kind : { "std::ifstream", "std::ofstream", "std::fstream" })
            for (auto at = code.find (kind); at != std::string::npos; at = code.find (kind, at + 1))
            {
                auto i = at + std::strlen (kind);
                while (i < code.size() && code[i] == ' ')
                    ++i;
                while (i < code.size() && (std::isalnum ((unsigned char) code[i]) || code[i] == '_'))
                    ++i;
                while (i < code.size() && code[i] == ' ')
                    ++i;
                if (i < code.size() && (code[i] == '(' || code[i] == '{') && i + 1 < code.size() && code[i + 1] != ')' && code[i + 1] != '}'
                    && ! viaHelper (code, i + 1))
                    add ("file stream of a std::string");
            }
        for (const auto& s : streams)
        {
            const auto call = s + ".open";
            for (auto at = code.find (call); at != std::string::npos; at = code.find (call, at + 1))
            {
                if (at > 0 && (std::isalnum ((unsigned char) code[at - 1]) || code[at - 1] == '_' || code[at - 1] == '.'))
                    continue;
                auto i = at + call.size();
                while (i < code.size() && code[i] == ' ')
                    ++i;
                if (i < code.size() && code[i] == '(' && ! viaHelper (code, i + 1))
                    add ("file stream opened with a std::string");
            }
        }
    }
    return found;
}

// The uses that are right as they are: the file, a piece of its line, and why.
struct Allowed
{
    const char* file;
    const char* needle;
    const char* reason;
};
inline const std::vector<Allowed>& allowList()
{
    static const std::vector<Allowed> list = {
        { "core/Utf8Path.h", "", "the helper itself: _wfopen on Windows, std::fopen / std::filesystem::path elsewhere (UTF-8 is the native encoding there)" },
        { "core/CacheCheck.cpp", "std::ifstream in (path,", "path = u8path (logFile), a std::filesystem::path made by upath::fromUtf8" },
        { "core/CacheCheck.cpp", "std::ofstream out (path,", "path = u8path (logFile), a std::filesystem::path made by upath::fromUtf8" },
        { "core/CacheCheck.cpp", "std::ofstream out (shorter,", "shorter = u8path (logFile + \".new\"), a std::filesystem::path made by upath::fromUtf8" },
        { "core/PluginDbFolder.cpp", "std::ifstream in (file,", "file is a const std::filesystem::path& (built with u8path = upath::fromUtf8)" },
        { "core/PluginDbFolder.cpp", "std::ofstream out (part,", "part is a std::filesystem::path beside file (built with u8path = upath::fromUtf8)" },
        { "core/FlInstall.cpp", "std::ifstream in (p,", "p is a const std::filesystem::path& (built with pathOf = upath::fromUtf8)" },
        { "core/FlatpakPlugins.h", "std::ifstream in (info)", "info is a const std::filesystem::path& (the running() parameter, default \"/.flatpak-info\")" },
        { "core/LynxVerbs.cpp", "std::fopen (f, \"r\")", "LYNX_VERB_FIT fitting harness only (not in builds), its file named by an environment variable" },
        { "core/SearchIndex.cpp", "opendir (folder.c_str())", "the POSIX branch (#ifndef _WIN32): paths are UTF-8 bytes there" },
        { "platform/ChildHygiene.cpp", "::opendir (\"/proc/self/fd\")", "Linux only, a fixed ASCII path" },
        { "ui/WindowHintsX11.cpp", "::opendir (\"/proc\")", "Linux only, a fixed ASCII path (192b's childProcesses)" },
        { "ui/WindowHintsX11.cpp", "::opendir (\"/proc/self/task\")", "Linux only, a fixed ASCII path (round 192b, childProcesses by thread)" },
        { "platform/PrefaultMemory.h", "std::fopen (\"/proc/self/maps\"", "Linux only, a fixed ASCII path" },
        { "core/PortableUpdate.cpp", "std::ofstream out (file,", "file is a const std::filesystem::path& (built with utf8Path = upath::fromUtf8)" },
        { "core/PortableUpdate.cpp", "std::ifstream in (file,", "file is a const std::filesystem::path& (built with utf8Path = upath::fromUtf8)" },
        { "platform/Package.cpp", "juce::String (name.c_str())", "name is a std::wstring: JUCE's wide-character constructor" },
    };
    return list;
}

inline bool allowed (const Finding& f, std::vector<int>& used)
{
    const auto& list = allowList();
    for (std::size_t i = 0; i < list.size(); ++i)
        if (f.file == list[i].file && f.text.find (list[i].needle) != std::string::npos)
        {
            ++used[i];
            return true;
        }
    return false;
}

inline std::filesystem::path sourceRoot()
{
    const auto here = std::filesystem::path (__FILE__).parent_path().parent_path() / "src";
    for (const auto& c : { here, std::filesystem::current_path() / "src", std::filesystem::current_path().parent_path() / "src" })
        if (std::filesystem::is_regular_file (c / "core" / "Utf8Path.h"))
            return c;
    return {};
}
} // namespace unicodepath190vi

TEST (unicodepath190vi_utf8_paths_round_trip)
{
    using namespace lynx;
    const auto& name = unicodepath190vi::folderName();
    CHECK (upath::toUtf8 (upath::fromUtf8 (name)) == name);
    CHECK (upath::toUtf8 (upath::fromUtf8 ("plain.wav")) == "plain.wav");
    const auto p = upath::fromUtf8 ("/a/" + name + "/x.wav");
    CHECK (upath::toUtf8 (p.filename()) == "x.wav");
    CHECK (upath::toUtf8 (p.parent_path().filename()) == name);
    CHECK (upath::toUtf8 (upath::fromUtf8 ("Fr\xC3\xBC" "h.wav").stem()) == "Fr\xC3\xBC" "h");
#if defined(_WIN32)
    // UTF-16, the surrogate pair included (what _wfopen and the W functions get)
    CHECK (upath::fromUtf8 ("T\xC3\xBC\xE4\xBE\x8B\xF0\x9F\x8E\xB5").native() == std::wstring (L"Tü例\U0001F3B5"));
    // bytes that are not UTF-8 never throw: U+FFFD (the open fails cleanly)
    CHECK (upath::fromUtf8 ("a\xFF" "b").native() == std::wstring (L"a�b"));
#endif
}

TEST (unicodepath190vi_writers_in_a_unicode_folder)
{
    using namespace lynx;
    unicodepath190vi::Folder folder;
    std::error_code ec;
    CHECK (std::filesystem::is_directory (folder.dir, ec));

    // the report's file: a WAV whose extra data (loop, markers) is added after it is written (Exporter.cpp)
    const auto wav = folder.file ("Frau unterm T\xC3\xBCrschlitz durchschieben.wav");
    audioedit::Document doc;
    doc.audio.sampleRate = 44100.0;
    doc.audio.channels.assign (2, std::vector<float> (4410, 0.25f));
    CHECK (edisonfx::writeWavFile (doc, wav));
    CHECK (std::filesystem::is_regular_file (upath::fromUtf8 (wav), ec));
    CHECK (exportopts::wavDataFrames (wav) == 4410);
    exportopts::WavExtras extras;
    extras.loop = true;
    extras.musicFrames = 4410;
    extras.markers.push_back ({ 100, "M\xC3\xA4rker" });
    CHECK (exportopts::appendWavExtras (wav, extras, 44100.0));
    const auto bytes = unicodepath190vi::readAll (wav);
    CHECK (bytes.find ("smpl") != std::string::npos);
    CHECK (bytes.find ("cue ") != std::string::npos);
    audioedit::Document back;
    CHECK (edisonfx::readWavFile (wav, back));
    CHECK (back.audio.frames() == 4410);
    // nothing written under another (ANSI-converted) name next to it
    int files = 0;
    for (const auto& e : std::filesystem::directory_iterator (folder.dir, ec))
        files += e.is_regular_file() ? 1 : 0;
    CHECK (files == 1);

    // a new project's free name: "Project_1" is taken in the Unicode folder (FL's Save as naming; before, the check
    // looked for another folder and offered a taken name)
    std::filesystem::create_directories (folder.dir / "Project_1", ec);
    CHECK (freeProjectName (upath::toUtf8 (folder.dir), "", true, ".flp") == "Project_2");

    // the C stream helper
    if (auto* f = upath::openFile (folder.file ("\xE4\xBE\x8B.txt"), "wb"))
    {
        std::fputs ("ok", f);
        std::fclose (f);
    }
    CHECK (unicodepath190vi::readAll (folder.file ("\xE4\xBE\x8B.txt")) == "ok");
}

TEST (unicodepath190vi_the_finder_sees_narrow_paths)
{
    using namespace unicodepath190vi;
    // (the finder on samples: else the check could pass by seeing nothing)
    CHECK (narrowPathUses ("    std::fstream f (path, std::ios::in | std::ios::out);\n", "a").size() == 1);
    CHECK (narrowPathUses ("    std::ofstream out (file + \".tmp\", std::ios::binary);\n", "a").size() == 1);
    CHECK (narrowPathUses ("    std::ifstream in;\n    in.open (local, std::ios::binary);\n", "a").size() == 1);
    CHECK (narrowPathUses ("    auto* f = std::fopen (p.c_str(), \"wb\");\n", "a").size() == 1);
    CHECK (narrowPathUses ("    FILE* f = fopen (name, \"rb\");\n", "a").size() == 1);
    CHECK (narrowPathUses ("#include <filesystem>\n    const std::filesystem::path p (s);\n", "a").size() == 1);
    CHECK (narrowPathUses ("#include <filesystem>\n    return fs::path (s).stem().string();\n", "a").size() == 2);
    CHECK (narrowPathUses ("    auto x = std::filesystem::path ((const char8_t*) s.c_str());\n", "a").size() == 2);
    CHECK (narrowPathUses ("    h = LoadLibraryA (name);\n", "a").size() == 1);
    CHECK (narrowPathUses ("    SNDFILE* s = sf_open (path.c_str(), SFM_READ, &info);\n", "a").size() == 1);
    CHECK (narrowPathUses ("    const juce::File f (path.c_str());\n", "a").size() == 1);
    // the right ways
    CHECK (narrowPathUses ("    std::ifstream in (upath::fromUtf8 (path), std::ios::binary);\n    in.open (upath::fromUtf8 (p));\n", "a").empty());
    CHECK (narrowPathUses ("fs::path u8path (const std::string& s) { return upath::fromUtf8 (s); }\n    std::ifstream in (u8path (path));\n", "a").empty());
    CHECK (narrowPathUses ("    auto* f = _wfopen (w.c_str(), L\"rb\");\n    auto* g = upath::openFile (p, \"rb\");\n", "a").empty());
    CHECK (narrowPathUses ("    // std::ofstream out (path);\n    log (\"fopen (x)\");\n    /* fopen (y)\n    sf_open (z) */\n", "a").empty());
    CHECK (narrowPathUses ("    std::ifstream in;\n    std::ofstream out {};\n    const juce::File f (juce::String::fromUTF8 (p.c_str()));\n", "a").empty());
    CHECK (narrowPathUses ("    auto s = stream.str();\n    auto t = name.string();\n", "a").empty()); // (no <filesystem>)
}

TEST (unicodepath190vi_no_narrow_file_api_on_a_path)
{
    using namespace unicodepath190vi;
    const auto root = sourceRoot();
    if (root.empty())
    {
        std::printf ("  (skipped: the sources are not next to the tests)\n");
        return;
    }
    std::vector<Finding> left;
    std::vector<int> used (allowList().size(), 0);
    int files = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator (root))
    {
        const auto ext = entry.path().extension().generic_string();
        if (! entry.is_regular_file() || (ext != ".cpp" && ext != ".h" && ext != ".inc" && ext != ".mm" && ext != ".c"))
            continue;
        std::ifstream in (entry.path(), std::ios::binary);
        std::stringstream text;
        text << in.rdbuf();
        ++files;
        const auto rel = std::filesystem::relative (entry.path(), root).generic_string();
        for (auto& f : narrowPathUses (text.str(), rel))
            if (rel == "core/Utf8Path.h")
                ++used[0];
            else if (! allowed (f, used))
                left.push_back (std::move (f));
    }
    for (const auto& f : left)
        std::printf ("  narrow path API (%s): src/%s:%d  %s\n", f.rule.c_str(), f.file.c_str(), f.line, f.text.c_str());
    for (std::size_t i = 0; i < used.size(); ++i)
        if (used[i] == 0)
            std::printf ("  stale allow-list entry: %s \"%s\"\n", allowList()[i].file, allowList()[i].needle);
    CHECK (files > 300);
    CHECK (left.empty());
    CHECK (std::find (used.begin(), used.end(), 0) == used.end());
}
