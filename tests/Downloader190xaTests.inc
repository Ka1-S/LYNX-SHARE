// Round 190xa (0.1.35 "Get from a link", part C): the user's own downloader, its logic (core/Downloader.h), and its own
// translation tables (resources/i18n/downloader/*.txt, embedded apart so builds without it carry none of its words).
// The app side (install from a local server, LYNX standing in for the downloader, Cancel, the panel) is
// --round190xatest / --selftest "round190xa" (src/Round190xaCheck.inc).

#include "core/Downloader.h"
#include "ui/I18nDownloader.h"

TEST (downloader190xa_release_files)
{
    namespace dl = lynx::downloader;
    CHECK (dl::assetFor ("windows", "x86_64") == "yt-dlp.exe");
    CHECK (dl::assetFor ("windows", "arm64") == "yt-dlp_arm64.exe");
    CHECK (dl::assetFor ("macos", "x86_64") == "yt-dlp_macos");
    CHECK (dl::assetFor ("macos", "arm64") == "yt-dlp_macos");
    CHECK (dl::assetFor ("linux", "x86_64") == "yt-dlp_linux");
    CHECK (dl::assetFor ("linux", "aarch64") == "yt-dlp_linux_aarch64");
    CHECK (dl::assetFor ("linux", "arm64") == "yt-dlp_linux_aarch64");
    CHECK (dl::assetFor ("freebsd", "x86_64").empty());
    CHECK (dl::programFileName ("windows") == "yt-dlp.exe");
    CHECK (dl::programFileName ("linux") == "yt-dlp");
    CHECK (std::string (dl::checksumsAsset) == "SHA2-256SUMS");
}

TEST (downloader190xa_links_it_accepts)
{
    namespace dl = lynx::downloader;
    std::string why;
    CHECK (dl::validLink ("https://example.org/track/123"));
    CHECK (dl::validLink ("http://example.org:8080/a?b=c&d=e#f"));
    CHECK (dl::validLink ("https://commons.wikimedia.org/wiki/File:Example.ogg"));
    CHECK (dl::validLink ("HTTPS://Example.org/x"));
    // only http / https with a host
    CHECK (! dl::validLink ("file:///etc/passwd", &why));
    CHECK (! why.empty());
    CHECK (! dl::validLink ("ftp://example.org/a.mp3"));
    CHECK (! dl::validLink ("javascript:alert(1)"));
    CHECK (! dl::validLink ("https://"));
    CHECK (! dl::validLink ("https:///path"));
    CHECK (! dl::validLink ("example.org/a"));
    CHECK (! dl::validLink (""));
    // nothing a pasted link never carries: spaces, quotes, backslashes, control characters, angle brackets, backticks
    CHECK (! dl::validLink ("https://example.org/a b"));
    CHECK (! dl::validLink ("https://example.org/a\"b"));
    CHECK (! dl::validLink ("https://example.org/a'b"));
    CHECK (! dl::validLink ("https://example.org/a\\b"));
    CHECK (! dl::validLink ("https://example.org/a\nb"));
    CHECK (! dl::validLink ("https://example.org/a\tb"));
    CHECK (! dl::validLink ("https://example.org/a`b`"));
    CHECK (! dl::validLink ("https://example.org/<b>"));
    CHECK (! dl::validLink (std::string ("https://example.org/a") + char (0x7f)));
    // a host that would read as an option or is empty
    CHECK (! dl::validLink ("https://-exec/a"));
    CHECK (! dl::validLink ("https://.example.org/"));
    // shell characters are harmless with an argument list: they stay part of the one argument
    CHECK (dl::validLink ("https://example.org/a;b$(c)|d&e"));
    // at most 2048 characters
    CHECK (dl::validLink ("https://example.org/" + std::string (2000, 'a')));
    CHECK (! dl::validLink ("https://example.org/" + std::string (2100, 'a')));
}

TEST (downloader190xa_arguments)
{
    namespace dl = lynx::downloader;
    const std::string link = "https://example.org/a;b$(c)";
    const auto args = dl::downloadArguments (link, "/tmp/x y", false, dl::maxFileBytes);
    CHECK (args.size() > 6);
    // the link last, after "--", one element as given
    CHECK (args.back() == link);
    CHECK (args[args.size() - 2] == "--");
    CHECK (std::count (args.begin(), args.end(), link) == 1);
    const auto has = [&args] (const std::string& a) { return std::find (args.begin(), args.end(), a) != args.end(); };
    const auto after = [&args] (const std::string& a) {
        const auto it = std::find (args.begin(), args.end(), a);
        return it != args.end() && it + 1 != args.end() ? *(it + 1) : std::string();
    };
    CHECK (has ("--ignore-config"));
    CHECK (has ("--no-playlist"));
    CHECK (has ("--newline"));
    CHECK (after ("-P") == "/tmp/x y");
    CHECK (after ("--max-filesize") == std::to_string (dl::maxFileBytes));
    CHECK (after ("-f") == dl::formatSelector (false));
    CHECK (after ("--print").find (dl::fileMarker) != std::string::npos);
    CHECK (after ("--progress-template").find (dl::progressMarker) != std::string::npos);
    // never a shell, never a post-processor that runs a command
    CHECK (! has ("--exec"));
    CHECK (! has ("-x"));
    for (const auto& a : args)
        CHECK (a.find ("--exec") == std::string::npos || a == link);
    // the format: audio only; without M4A, MP3 / FLAC / WAV / Vorbis before M4A; with it, M4A ahead of MP3
    const auto plain = dl::formatSelector (false), m4a = dl::formatSelector (true);
    CHECK (plain.find ("bestaudio") != std::string::npos);
    // (round 190xc: Opus / Vorbis first, with [ext!=m4a] in their filters, so look at the ext= choices)
    CHECK (plain.find ("ext=mp3") != std::string::npos && plain.find ("ext=mp3") < plain.find ("ext=m4a"));
    CHECK (m4a.find ("ext=m4a") < m4a.find ("ext=mp3"));
    CHECK (plain.find ("flac") < plain.find ("mp3"));
    CHECK (dl::versionArguments().back() == "--version");
    CHECK (dl::versionFromOutput ("2026.12.06\n") == "2026.12.06");
    CHECK (dl::versionFromOutput ("  2026.12.06.232403\r\n") == "2026.12.06.232403");
    CHECK (dl::versionFromOutput ("Traceback (most recent call last):\n").empty());
    CHECK (dl::versionFromOutput ("").empty());
}

TEST (downloader190xa_output_lines)
{
    namespace dl = lynx::downloader;
    auto p = dl::parseProgress ("LYNXPROG 500 1000 NA");
    CHECK (p.valid && p.done == 500 && p.total == 1000 && std::abs (p.fraction() - 0.5) < 1e-9);
    p = dl::parseProgress ("LYNXPROG 300 NA 1200.5");
    CHECK (p.valid && p.done == 300 && p.total == 1200); // the estimate when the size is unknown
    p = dl::parseProgress ("LYNXPROG 300 NA NA");
    CHECK (p.valid && p.total == 0 && p.fraction() < 0.0);
    CHECK (! dl::parseProgress ("[download]  50.0% of 1.00MiB").valid);
    CHECK (! dl::parseProgress ("LYNXPROG abc").valid);
    CHECK (dl::parseFileLine ("LYNXFILE=/home/u/x/My song.m4a") == "/home/u/x/My song.m4a");
    CHECK (dl::parseFileLine ("LYNXFILE=C:\\Users\\u\\x.mp3\r") == "C:\\Users\\u\\x.mp3");
    CHECK (dl::parseFileLine ("[info] LYNXFILE=x").empty());
    CHECK (dl::parseFileLine ("").empty());
}

TEST (downloader190xa_errors)
{
    namespace dl = lynx::downloader;
    using K = dl::ErrorKind;
    std::string line;
    CHECK (dl::classifyError ("[generic] x\nERROR: Unsupported URL: https://example.org/x\n", &line) == K::unsupported);
    CHECK (line.find ("Unsupported URL") != std::string::npos && line.find ("ERROR:") == std::string::npos);
    CHECK (dl::classifyError ("ERROR: [site] abc: Unable to extract title; please report this issue") == K::extractor);
    CHECK (dl::classifyError ("ERROR: [site] abc: Unable to download JSON metadata: HTTP Error 404") != K::none);
    CHECK (dl::classifyError ("ERROR: [site] abc: Sign in to confirm your age") == K::needsLogin);
    CHECK (dl::classifyError ("ERROR: [site] abc: This video is private") == K::needsLogin);
    CHECK (dl::classifyError ("ERROR: [site] abc: This content is not available in your country") == K::unavailable);
    CHECK (dl::classifyError ("ERROR: [site] abc: This track has been removed") == K::unavailable);
    CHECK (dl::classifyError ("ERROR: [site] abc: Requested format is not available. Use --list-formats") == K::noFormat);
    CHECK (dl::classifyError ("[download] File is larger than max-filesize (2000 bytes > 1000 bytes). Aborting.") == K::tooLarge);
    CHECK (dl::classifyError ("ERROR: Unable to download webpage: <urlopen error [Errno -2] Name or service not known>") == K::network);
    CHECK (dl::classifyError ("ERROR: something new") == K::other);
    CHECK (dl::classifyError ("[download] 100%\n") == K::none);
    CHECK (dl::classifyError ("") == K::none);
    // the last ERROR line counts
    CHECK (dl::classifyError ("ERROR: Unsupported URL: a\nERROR: [x] y: Unable to extract data\n") == K::extractor);
    // a word in a title is not an error kind ("account", "geo" in a page name)
    CHECK (dl::classifyError ("[info] My account of geography\nERROR: something new") == K::other);
}

TEST (downloader190xa_settings_and_updates)
{
    namespace dl = lynx::downloader;
    dl::Settings s;
    CHECK (! s.consent && s.autoUpdate && s.customPath.empty() && s.lastCheckMs == 0 && s.installedTag.empty());
    s.consent = true;
    s.autoUpdate = false;
    s.customPath = "/opt/my tools/yt-dlp";
    s.lastCheckMs = 1765200000000;
    s.installedTag = "2026.12.06";
    const auto back = dl::parseSettings (dl::formatSettings (s));
    CHECK (back.consent && ! back.autoUpdate && back.customPath == s.customPath && back.lastCheckMs == s.lastCheckMs && back.installedTag == s.installedTag);
    // unknown or broken lines are ignored
    const auto odd = dl::parseSettings ("junk\nconsent=1\nlastCheckMs=abc\nfuture=7\n");
    CHECK (odd.consent && odd.lastCheckMs == 0 && odd.autoUpdate);
    CHECK (! dl::parseSettings ("").consent);
    // once a day, only LYNX's own copy, only with automatic updates on
    dl::Settings u;
    u.lastCheckMs = 1000000;
    const auto day = dl::checkIntervalMs;
    CHECK (! dl::updateDue (u, true, 1000000 + day - 1));
    CHECK (dl::updateDue (u, true, 1000000 + day));
    CHECK (! dl::updateDue (u, false, 1000000 + 2 * day));
    u.autoUpdate = false;
    CHECK (! dl::updateDue (u, true, 1000000 + 2 * day));
    u.autoUpdate = true;
    CHECK (dl::updateDue (u, true, 1000)); // a clock that went back
    u.lastCheckMs = 0;
    CHECK (dl::updateDue (u, true, 5));
    CHECK (dl::isNewer ("2026.12.06", "2026.11.12"));
    CHECK (dl::isNewer ("2026.12.06.232403", "2026.12.06"));
    CHECK (! dl::isNewer ("2026.12.06", "2026.12.06"));
    CHECK (! dl::isNewer ("2026.11.12", "2026.12.06"));
    CHECK (dl::isNewer ("2026.12.06", ""));
    CHECK (! dl::isNewer ("", "2026.12.06"));
}

// The downloader's own translation tables: embedded and current, every trd() text in them (or in the main tables), the 14
// languages alike, none of their keys in the main tables (a Store build must not carry the downloader's words), and no
// text names a video site.
TEST (downloader190xa_translation_tables)
{
    using namespace i18ntest;
    std::vector<std::string> duplicates;
    const auto mainTable = parseTable (readFile ("resources/i18n/pt-BR.txt"), duplicates);
    std::map<std::string, std::set<std::string>> keysByLanguage;
    int files = 0;
    for (const auto& entry : std::filesystem::directory_iterator ("resources/i18n/downloader"))
    {
        if (entry.path().extension() != ".txt")
            continue;
        ++files;
        const auto id = entry.path().stem().string();
        const auto text = readFile (entry.path());
        duplicates.clear();
        const auto table = parseTable (text, duplicates);
        CHECK (duplicates.empty());
        CHECK (std::filesystem::exists ("resources/i18n/" + id + ".txt"));
        for (const auto& [english, translated] : table)
        {
            keysByLanguage[id].insert (english);
            CHECK (! translated.empty());
            if (placeholders (english) != placeholders (translated))
            {
                std::printf ("  %s: placeholders differ: \"%s\"\n", id.c_str(), english.c_str());
                CHECK (false);
            }
            if (id == "pt-BR" && mainTable.count (english) != 0)
            {
                std::printf ("  \"%s\" is in both the main and the downloader table\n", english.c_str());
                CHECK (false);
            }
            for (const auto* site : { "YouTube", "Youtube", "youtube" })
                CHECK (english.find (site) == std::string::npos && translated.find (site) == std::string::npos);
        }
        const lynx::i18n::data::Table* found = nullptr;
        for (const auto& t : lynx::i18n::data::downloaderTables)
            if (id == t.id)
                found = &t;
        CHECK (found != nullptr);
        if (found == nullptr)
            continue;
        const auto unpacked = lynx::inflateZlib (found->zlib, found->zlibSize, false, found->textSize + 16);
        const bool same = unpacked && unpacked->size() == text.size() && std::memcmp (unpacked->data(), text.data(), text.size()) == 0;
        CHECK (same);
        if (! same)
            std::printf ("  downloader/%s.txt changed since the last python3 tools/make_i18n.py\n", id.c_str());
    }
    CHECK (files == 14);
    CHECK (files == (int) std::size (lynx::i18n::data::downloaderTables));
    for (const auto& [id, keys] : keysByLanguage)
        if (keys != keysByLanguage["pt-BR"])
        {
            std::printf ("  downloader/%s.txt has other keys than downloader/pt-BR.txt\n", id.c_str());
            CHECK (false);
        }

    // every trd ("...") text of the sources is in the downloader table or the main one
    int texts = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator ("src"))
    {
        const auto ext = entry.path().extension().string();
        if (! entry.is_regular_file() || (ext != ".cpp" && ext != ".h" && ext != ".inc"))
            continue;
        const auto text = readFile (entry.path());
        for (auto at = text.find ("trd ("); at != std::string::npos; at = text.find ("trd (", at + 1))
        {
            if (at > 0 && (std::isalnum ((unsigned char) text[at - 1]) || text[at - 1] == '_'))
                continue;
            auto pos = text.find_first_not_of (" \t\n", at + 5);
            std::string key, raw;
            bool any = false;
            while (pos != std::string::npos && quoted (text, pos, raw))
            {
                key += raw;
                any = true;
                pos = text.find_first_not_of (" \t\n", pos);
            }
            if (! any)
                continue;
            ++texts;
            key = unescape (key);
            if (keysByLanguage["pt-BR"].count (key) == 0 && mainTable.count (key) == 0)
            {
                std::printf ("  trd text in no table: \"%s\" (%s)\n", key.c_str(), entry.path().filename().string().c_str());
                CHECK (false);
            }
        }
    }
    CHECK (texts > 40);
}
