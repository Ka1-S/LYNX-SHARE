#include "core/Downloader.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>

#include "core/UpdateCheck.h"

namespace lynx::downloader
{
namespace
{
std::string lower (std::string s)
{
    for (auto& c : s)
        c = (char) std::tolower ((unsigned char) c);
    return s;
}

std::string trim (const std::string& s)
{
    const auto a = s.find_first_not_of (" \t\r\n");
    if (a == std::string::npos)
        return {};
    const auto b = s.find_last_not_of (" \t\r\n");
    return s.substr (a, b - a + 1);
}

bool contains (const std::string& haystack, const char* needle) { return haystack.find (needle) != std::string::npos; }
} // namespace

std::string assetFor (const std::string& os, const std::string& cpu)
{
    const auto arm = cpu == "arm64" || cpu == "aarch64";
    const auto x64 = cpu == "x86_64" || cpu == "x64" || cpu == "amd64";
    if (os == "windows")
        return x64 ? "yt-dlp.exe" : arm ? "yt-dlp_arm64.exe" : "";
    if (os == "macos")
        return arm || x64 ? "yt-dlp_macos" : ""; // (one universal file)
    if (os == "linux")
        return x64 ? "yt-dlp_linux" : arm ? "yt-dlp_linux_aarch64" : "";
    return {};
}

std::string programFileName (const std::string& os) { return os == "windows" ? "yt-dlp.exe" : "yt-dlp"; }

std::string jsRuntimeAssetFor (const std::string& os, const std::string& cpu)
{
    const auto arm = cpu == "arm64" || cpu == "aarch64";
    const auto x64 = cpu == "x86_64" || cpu == "x64" || cpu == "amd64";
    if (! arm && ! x64)
        return {};
    const std::string arch = arm ? "aarch64" : "x86_64";
    if (os == "windows")
        return "deno-" + arch + "-pc-windows-msvc.zip";
    if (os == "macos")
        return "deno-" + arch + "-apple-darwin.zip";
    if (os == "linux")
        return "deno-" + arch + "-unknown-linux-gnu.zip";
    return {};
}

std::string jsRuntimeSumsAsset (const std::string& asset) { return asset + ".sha256sum"; }

std::string jsRuntimeFileName (const std::string& os) { return os == "windows" ? "deno.exe" : "deno"; }

std::string checksumInText (const std::string& text)
{
    // the first run of exactly 64 hex digits
    std::size_t run = 0;
    for (std::size_t i = 0; i <= text.size(); ++i)
    {
        const auto hex = i < text.size() && std::isxdigit ((unsigned char) text[i]);
        if (hex)
        {
            ++run;
            continue;
        }
        if (run == 64)
            return lower (text.substr (i - 64, 64));
        run = 0;
    }
    return {};
}

std::string sha256FromDigest (const std::string& digest)
{
    const std::string lead = "sha256:";
    if (digest.size() != lead.size() + 64 || lower (digest.substr (0, lead.size())) != lead)
        return {};
    const auto hex = digest.substr (lead.size());
    return std::all_of (hex.begin(), hex.end(), [] (char c) { return std::isxdigit ((unsigned char) c) != 0; }) ? lower (hex) : std::string();
}

std::string jsRuntimeVersionFromOutput (const std::string& output)
{
    std::istringstream in (output);
    std::string line;
    while (std::getline (in, line))
    {
        line = trim (line);
        if (line.empty())
            continue;
        if (line.rfind ("deno ", 0) != 0)
            return {};
        auto v = line.substr (5);
        v = v.substr (0, v.find_first_of (" \t("));
        return update::parseVersion (v).valid ? v : std::string();
    }
    return {};
}

bool needsJsRuntime (const std::string& output)
{
    std::istringstream in (output);
    std::string line;
    while (std::getline (in, line))
    {
        const auto l = lower (trim (line));
        if ((l.rfind ("warning:", 0) == 0 || l.rfind ("error:", 0) == 0)
            && (contains (l, "no supported javascript runtime") || contains (l, "supported javascript runtime and")
                || contains (l, "js runtime") || contains (l, "javascript runtime could")))
            return true;
    }
    return false;
}

bool refusedJsRuntimeOption (const std::string& output)
{
    const auto l = lower (output);
    return contains (l, "no such option") && contains (l, "--js-runtimes");
}

bool validLink (const std::string& url, std::string* why)
{
    const auto fail = [why] (const char* reason) {
        if (why != nullptr)
            *why = reason;
        return false;
    };
    if (url.empty())
        return fail ("empty");
    if (url.size() > 2048)
        return fail ("longer than 2048 characters");
    for (const auto c : url)
    {
        const auto u = (unsigned char) c;
        if (u < 0x21 || u == 0x7f)
            return fail ("a space or a control character");
        if (c == '"' || c == '\'' || c == '\\' || c == '`' || c == '<' || c == '>')
            return fail ("a quote, a backslash or an angle bracket");
    }
    const auto l = lower (url);
    std::size_t hostAt = 0;
    if (l.rfind ("https://", 0) == 0)
        hostAt = 8;
    else if (l.rfind ("http://", 0) == 0)
        hostAt = 7;
    else
        return fail ("not an http or https link");
    const auto hostEnd = url.find_first_of ("/?#", hostAt);
    auto host = url.substr (hostAt, hostEnd == std::string::npos ? std::string::npos : hostEnd - hostAt);
    if (const auto at = host.rfind ('@'); at != std::string::npos)
        host = host.substr (at + 1);
    if (host.empty() || host[0] == '.' || host[0] == '-' || host[0] == ':')
        return fail ("no host");
    return true;
}

std::string formatSelector (bool canDecodeM4a)
{
    // (no conversion: one audio file as the site has it. "bestaudio" alone last: anything else is converted with the
    // user's ffmpeg when there is one, else refused with what to do. Opus and Vorbis in WebM or Ogg are LYNX's own reader's,
    // round 190xc; never in an MPEG-4 file, which LYNX doesn't read for them)
    const std::string lossless = "bestaudio[ext=flac]/bestaudio[ext=wav]";
    const std::string opus = "bestaudio[acodec=opus][ext!=mp4][ext!=m4a]", vorbis = "bestaudio[acodec=vorbis][ext!=mp4][ext!=m4a]";
    // (round 191d, NOTES-SWEEP B46: a WebM whose audio codec the site does not name, e.g. a Wikimedia Commons source file
    // listed as "unknown", still holds Opus or Vorbis (the only audio codecs WebM allows): take the source file before a
    // transcode. The choice is made from the format list yt-dlp already has, no extra request)
    const std::string webm = "bestaudio[ext=webm]";
    const std::string mp3 = "bestaudio[ext=mp3]", m4a = "bestaudio[ext=m4a]";
    if (canDecodeM4a)
        return lossless + "/" + opus + "/" + vorbis + "/" + webm + "/" + m4a + "/" + mp3 + "/bestaudio/best";
    return lossless + "/" + opus + "/" + vorbis + "/" + webm + "/" + mp3 + "/" + m4a + "/bestaudio/best";
}

std::vector<std::string> downloadArguments (const std::string& url, const std::string& folder, bool canDecodeM4a, std::int64_t maxBytes,
                                            const std::string& jsRuntime)
{
    std::vector<std::string> args { "--ignore-config",
             "--no-playlist",
             "--no-write-thumbnail",
             "--no-write-subs",
             "--no-mtime",
             "--no-colors",
             "--newline",
             "--progress",
             "--progress-template",
             std::string ("download:") + progressMarker + "%(progress.downloaded_bytes)s %(progress.total_bytes)s %(progress.total_bytes_estimate)s",
             "--print",
             std::string ("after_move:") + fileMarker + "%(filepath)s",
             "--windows-filenames",
             "--max-filesize",
             std::to_string (maxBytes),
             "-f",
             formatSelector (canDecodeM4a),
             "-P",
             folder,
             "-o",
             "%(title).100B.%(ext)s" };
    if (! jsRuntime.empty())
    {
        args.push_back ("--js-runtimes");
        args.push_back ("deno:" + jsRuntime);
    }
    args.push_back ("--");
    args.push_back (url);
    return args;
}

std::vector<std::string> versionArguments() { return { "--ignore-config", "--version" }; }

std::string versionFromOutput (const std::string& output)
{
    std::istringstream in (output);
    std::string line;
    while (std::getline (in, line))
    {
        line = trim (line);
        if (line.empty())
            continue;
        return update::parseVersion (line).valid && std::isdigit ((unsigned char) line[0]) ? line : std::string();
    }
    return {};
}

Progress parseProgress (const std::string& line)
{
    Progress p;
    const auto at = line.find (progressMarker);
    if (at == std::string::npos)
        return p;
    std::istringstream in (line.substr (at + std::string (progressMarker).size()));
    std::string done, total, estimate;
    in >> done >> total >> estimate;
    const auto number = [] (const std::string& s) -> std::int64_t {
        if (s.empty() || ! (std::isdigit ((unsigned char) s[0])))
            return 0;
        return (std::int64_t) std::strtod (s.c_str(), nullptr);
    };
    if (done.empty() || ! std::isdigit ((unsigned char) done[0]))
        return p;
    p.valid = true;
    p.done = number (done);
    p.total = number (total);
    if (p.total <= 0)
        p.total = number (estimate);
    return p;
}

std::string parseFileLine (const std::string& line)
{
    const auto t = trim (line);
    return t.rfind (fileMarker, 0) == 0 ? t.substr (std::string (fileMarker).size()) : std::string();
}

ErrorKind classifyError (const std::string& output, std::string* errorLine)
{
    std::istringstream in (output);
    std::string line, last;
    bool tooLarge = false;
    while (std::getline (in, line))
    {
        line = trim (line);
        if (line.rfind ("ERROR:", 0) == 0)
            last = trim (line.substr (6));
        if (contains (line, "larger than max-filesize"))
            tooLarge = true;
    }
    if (errorLine != nullptr)
        *errorLine = last;
    if (last.empty())
        return tooLarge ? ErrorKind::tooLarge : ErrorKind::none;
    const auto l = lower (last);
    const auto has = [&l] (const char* s) { return contains (l, s); };
    if (has ("unsupported url"))
        return ErrorKind::unsupported;
    if (has ("requested format is not available") || has ("no video formats") || has ("no audio formats"))
        return ErrorKind::noFormat;
    if (has ("sign in") || has ("login") || has ("log in") || has ("private") || has ("members-only") || has ("members only") || has ("--cookies")
        || has ("age-restricted") || has ("confirm your age") || has ("your account"))
        return ErrorKind::needsLogin;
    if (has ("name or service not known") || has ("temporary failure in name resolution") || has ("getaddrinfo failed") || has ("timed out")
        || has ("connection refused") || has ("network is unreachable") || has ("no address associated") || has ("connection reset"))
        return ErrorKind::network;
    if (has ("http error 404") || has ("unavailable") || has ("not available in your country") || has ("geo restrict") || has ("geo-restrict") || has ("geo-blocked") || has ("has been removed")
        || has ("will begin in") || has ("is offline") || has ("premieres in") || has ("copyright"))
        return ErrorKind::unavailable;
    if (has ("unable to extract") || has ("signature extraction failed") || has ("nsig extraction failed") || has ("unable to download json")
        || has ("failed to parse json") || has ("http error 403") || has ("please report this issue") || has ("yt-dlp -u")
        || has ("unable to download api page") || has ("player response"))
        return ErrorKind::extractor;
    return ErrorKind::other;
}

Settings parseSettings (const std::string& text)
{
    Settings s;
    std::istringstream in (text);
    std::string line;
    while (std::getline (in, line))
    {
        const auto eq = line.find ('=');
        if (eq == std::string::npos)
            continue;
        const auto key = trim (line.substr (0, eq));
        auto value = line.substr (eq + 1);
        if (! value.empty() && value.back() == '\r')
            value.pop_back();
        if (key == "consent")
            s.consent = trim (value) == "1";
        else if (key == "autoUpdate")
            s.autoUpdate = trim (value) != "0";
        else if (key == "customPath")
            s.customPath = value;
        else if (key == "lastCheckMs")
            s.lastCheckMs = std::strtoll (trim (value).c_str(), nullptr, 10);
        else if (key == "installedTag")
            s.installedTag = trim (value);
        else if (key == "jsLastCheckMs")
            s.jsLastCheckMs = std::strtoll (trim (value).c_str(), nullptr, 10);
        else if (key == "jsInstalledTag")
            s.jsInstalledTag = trim (value);
    }
    return s;
}

std::string formatSettings (const Settings& s)
{
    std::ostringstream out;
    out << "consent=" << (s.consent ? 1 : 0) << "\n"
        << "autoUpdate=" << (s.autoUpdate ? 1 : 0) << "\n"
        << "customPath=" << s.customPath << "\n"
        << "lastCheckMs=" << s.lastCheckMs << "\n"
        << "installedTag=" << s.installedTag << "\n"
        << "jsLastCheckMs=" << s.jsLastCheckMs << "\n"
        << "jsInstalledTag=" << s.jsInstalledTag << "\n";
    return out.str();
}

bool updateDue (const Settings& s, bool ownCopyInstalled, std::int64_t nowMs)
{
    if (! ownCopyInstalled || ! s.autoUpdate)
        return false;
    return s.lastCheckMs <= 0 || nowMs < s.lastCheckMs || nowMs - s.lastCheckMs >= checkIntervalMs;
}

bool jsRuntimeUpdateDue (const Settings& s, bool ownCopyInstalled, std::int64_t nowMs)
{
    if (! ownCopyInstalled || ! s.autoUpdate)
        return false;
    return s.jsLastCheckMs <= 0 || nowMs < s.jsLastCheckMs || nowMs - s.jsLastCheckMs >= checkIntervalMs;
}

bool isNewer (const std::string& latestTag, const std::string& installedTag)
{
    const auto latest = update::parseVersion (latestTag);
    if (! latest.valid)
        return false;
    const auto installed = update::parseVersion (installedTag);
    return ! installed.valid || update::compare (latest, installed) > 0;
}
} // namespace lynx::downloader
