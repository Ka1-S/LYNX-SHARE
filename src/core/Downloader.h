#pragma once

// Round 190xa (0.1.35 "Get from a link", part C; study /mnt/e/lynx-work/ytimport_190uh/STUDY.md option C, the owner's
// 12-08 approval): the user's own downloader, the logic without JUCE (tests/Downloader190xaTests.inc; the app side is
// ui/Downloader.h).
//
// The downloader is yt-dlp (Unlicense), a free third-party program LYNX never ships: the user installs it from its
// official GitHub release with one click (LYNX checks it against the release's SHA2-256SUMS), points LYNX at a copy of
// their own, or LYNX finds one already installed. GitHub and site builds only: the Microsoft Store package is built
// without any of it (LYNX_DOWNLOADER=0, scripts/build-windows-zig.sh; scripts/make-msix-layout.py refuses an exe that
// carries it).
//
// Here: which release file fits this computer, the checks on a pasted link (the downloader runs with an argument list,
// never a shell, and gets only http / https links), the arguments it gets (audio only, in a format LYNX opens), what its
// output lines say (progress, the saved file, the kind of error), the settings file and the once-a-day update rule.

#include <cstdint>
#include <string>
#include <vector>

namespace lynx::downloader
{
// --- the release ---------------------------------------------------------------------------------------------------
// GitHub's API for the newest release of the downloader, its releases page and its project page (the consent's
// "Open official page")
constexpr const char* latestReleaseUrl = "https://api.github.com/repos/yt-dlp/yt-dlp/releases/latest";
constexpr const char* officialPage = "https://github.com/yt-dlp/yt-dlp";
constexpr const char* toolName = "yt-dlp";
constexpr const char* licenceName = "Unlicense";
constexpr const char* checksumsAsset = "SHA2-256SUMS";

// The release file for an OS ("windows", "macos", "linux") and a CPU ("x86_64", "arm64" / "aarch64"): "yt-dlp.exe",
// "yt-dlp_arm64.exe", "yt-dlp_macos" (universal), "yt-dlp_linux", "yt-dlp_linux_aarch64"; "" when there is none.
std::string assetFor (const std::string& os, const std::string& cpu);
// The installed program's file name: "yt-dlp.exe" on Windows, else "yt-dlp"
std::string programFileName (const std::string& os);

// --- links ---------------------------------------------------------------------------------------------------------
// Whether `url` may be handed to the downloader: http:// or https:// with a host, at most 2048 characters, no spaces,
// quotes, backslashes or control characters (a pasted link never carries them), and nothing that would read as an
// option. `why` (optional) gets an English reason.
bool validLink (const std::string& url, std::string* why = nullptr);

// --- the JavaScript runtime (round 190xc) ----------------------------------------------------------------------------
// Some sites' newest extractors need a JavaScript runtime: Deno (MIT), offered like the downloader itself (one click,
// from its official GitHub release, SHA-256 checked, kept in the tools folder, updated on the same daily rule) when the
// downloader says it needs one, or from Settings › Downloader. LYNX hands it to the downloader with --js-runtimes.
constexpr const char* jsRuntimeReleaseUrl = "https://api.github.com/repos/denoland/deno/releases/latest";
constexpr const char* jsRuntimePage = "https://github.com/denoland/deno";
constexpr const char* jsRuntimeName = "Deno";
constexpr const char* jsRuntimeLicence = "MIT";
// The release file (a zip holding the one program) for an OS and a CPU: "deno-x86_64-pc-windows-msvc.zip",
// "deno-aarch64-apple-darwin.zip", "deno-x86_64-unknown-linux-gnu.zip"...; "" when there is none
std::string jsRuntimeAssetFor (const std::string& os, const std::string& cpu);
// Its checksum file in the release: "<asset>.sha256sum"
std::string jsRuntimeSumsAsset (const std::string& asset);
// The program's name: "deno.exe" on Windows, else "deno" (also its name inside the zip)
std::string jsRuntimeFileName (const std::string& os);
// The SHA-256 in a one-file checksum listing, in either form the release uses ("<hex>  <name>", or PowerShell's
// "Hash : <HEX>"), lower case; "" when there is none
std::string checksumInText (const std::string& text);
// GitHub's own digest of a release file ("sha256:<hex>"), lower case; "" when it is something else
std::string sha256FromDigest (const std::string& digest);
// "deno 2.9.8 (stable, release, ...)" -> "2.9.8"; "" when it is not Deno's answer
std::string jsRuntimeVersionFromOutput (const std::string& output);
// The downloader's output says a JavaScript runtime is missing (its warning, or its error)
bool needsJsRuntime (const std::string& output);
// The downloader is too old for --js-runtimes (it answers "no such option")
bool refusedJsRuntimeOption (const std::string& output);

// --- running it ----------------------------------------------------------------------------------------------------
// The format choice: audio only, best first among what LYNX opens without help. Opus (WebM, Ogg) and Vorbis are read by
// LYNX itself on every OS (round 190xc), so they come right after lossless. `canDecodeM4a`: the system (Windows, macOS)
// or the user's ffmpeg (Linux) reads M4A / AAC; then M4A comes before MP3, else after it.
std::string formatSelector (bool canDecodeM4a);

// What the downloader's output says about the saved file and the progress (the arguments below ask for these lines)
constexpr const char* fileMarker = "LYNXFILE=";
constexpr const char* progressMarker = "LYNXPROG ";

// The argument list (after the program): `url` (checked with validLink first), saved under `folder` as "<title>.<ext>"
// (the title cut at 100 bytes), at most `maxBytes`. --ignore-config (no user configuration can add commands), no
// playlist, no thumbnails or subtitles, and the lines above for the file and the progress. The link comes last, after
// "--", so it can never be read as an option.
// `jsRuntime`: the JavaScript runtime's program to hand over ("--js-runtimes deno:<path>"), "" for none.
std::vector<std::string> downloadArguments (const std::string& url, const std::string& folder, bool canDecodeM4a, std::int64_t maxBytes,
                                            const std::string& jsRuntime = {});
// The version query ("--version") and its answer's first line ("2026.12.06"), "" when it is not a version
std::vector<std::string> versionArguments();
std::string versionFromOutput (const std::string& output);

struct Progress
{
    bool valid = false;
    std::int64_t done = 0, total = 0; // bytes; total 0 = unknown
    double fraction() const noexcept { return total > 0 ? (double) done / (double) total : -1.0; }
};
// One output line: a progress line ("LYNXPROG <done> <total> <estimate>", "NA" for unknown values)
Progress parseProgress (const std::string& line);
// One output line: the saved file's path ("LYNXFILE=<path>"), else ""
std::string parseFileLine (const std::string& line);

enum class ErrorKind
{
    none,
    unsupported,   // the downloader doesn't know the site
    extractor,     // the site changed and the downloader no longer reads it: an update usually fixes it
    needsLogin,    // private, members-only, age or login checks: LYNX never signs in
    unavailable,   // removed, blocked in this country, a live stream not over
    tooLarge,      // over the size limit
    noFormat,      // nothing LYNX can open
    network,       // no connection
    other,
    jsRuntime      // the site needs a JavaScript runtime the downloader doesn't have (round 190xc)
};
// The kind of error the output's "ERROR:" lines describe (the last one counts), and that line without its prefix
ErrorKind classifyError (const std::string& output, std::string* errorLine = nullptr);

// The output kept from a run: at most `maxChars` (the last ones), so a tool that floods its output can't fill memory
constexpr std::size_t maxOutputChars = 64 * 1024;
// How long one download may run, and how large its file may be
constexpr std::int64_t maxRunMs = 30LL * 60 * 1000;
constexpr std::int64_t maxFileBytes = (std::int64_t) 1 << 30;

// --- settings (downloader.txt in the settings folder) ----------------------------------------------------------------
struct Settings
{
    bool consent = false;       // the user agreed to the first-use notice (responsible for each site's terms)
    bool autoUpdate = true;     // LYNX's own copy is kept up to date (checked at start, at most once a day)
    std::string customPath;     // Settings › Downloader › Use a custom path; "" = LYNX's copy, else one found
    std::int64_t lastCheckMs = 0; // when the newest release was last asked for
    std::string installedTag;   // the release LYNX's own copy came from ("2026.12.06"); "" = none installed by LYNX
    std::int64_t jsLastCheckMs = 0; // the JavaScript runtime's: when its newest release was last asked for
    std::string jsInstalledTag;     // and the release LYNX's copy came from ("v2.9.8"); "" = none installed by LYNX
};
Settings parseSettings (const std::string& text);
std::string formatSettings (const Settings& s);

// The automatic update check is due: LYNX's copy installed, automatic updates on, the last check a day or more ago (or
// in the future: a clock that went back)
constexpr std::int64_t checkIntervalMs = 24LL * 60 * 60 * 1000;
bool updateDue (const Settings& s, bool ownCopyInstalled, std::int64_t nowMs);
// The same rule for LYNX's copy of the JavaScript runtime (the same "keep up to date" switch)
bool jsRuntimeUpdateDue (const Settings& s, bool ownCopyInstalled, std::int64_t nowMs);
// The release `latestTag` is newer than `installedTag` (dates as versions: "2026.12.06" > "2026.11.12"); an empty or
// unreadable installed tag counts as older
bool isNewer (const std::string& latestTag, const std::string& installedTag);
} // namespace lynx::downloader
