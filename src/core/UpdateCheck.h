#pragma once

// In-app update check (round 166b), the logic without JUCE (tested in isolation; the app side is ui/Updater.h):
// - the GitHub releases list of Ka1-S/LYNX-SHARE (JSON) parsed into releases, drafts skipped, prereleases included;
// - semantic-version comparison of a release tag ("v0.1.21-alpha") with the running version (CMake's "0.1.20");
// - the build flavour LYNX runs as (installer, portable zip, Store, macOS, AppImage, tar.gz), the update method and
//   the release asset that flavour uses;
// - the release's SHA256SUMS.txt line for a file;
// - the release notes (Markdown) as readable lines;
// - the settings file (automatic check on/off, the skipped version, the time of the last check, the version an update
//   replaced);
// - going back to the previous version (round 190gh, B2): which release Help › "Go back to <version>..." installs.

#include <cstdint>
#include <string>
#include <vector>

namespace lynx::update
{
// --- versions ---------------------------------------------------------------------------------------------------
struct Version
{
    int major = 0, minor = 0, patch = 0;
    int revision = 0;             // round 190hl: a fourth number ("0.1.28.1", a hotfix of 0.1.28); 0 when absent
    std::vector<std::string> pre; // "alpha", "1" for "-alpha.1"; empty for a release
    bool valid = false;
    std::string text() const;     // "0.1.21-alpha"; "0.1.28.1-alpha" (the fourth number only when it is not 0)
};

// "v0.1.21-alpha", "0.1.21", "0.1" (patch 0), "0.1.28.1" (round 190hl), "V1.2.3-rc.1+build.5" (build metadata
// ignored); invalid otherwise. (LYNX SHARE 0.1.28 and older read only two or three numbers: they drop a release whose
// tag has four, so they never offer it.)
Version parseVersion (const std::string& text);

// <0, 0, >0 like strcmp: the numbers first (major, minor, patch, revision), then the prerelease identifiers compared
// one by one by semver 2.0 precedence (numeric ones as numbers, below alphanumeric ones; a shorter list sorts first
// when equal so far: "1.0.0-alpha" < "1.0.0-alpha.1" < "1.0.0-beta").
// Round 190hl: a version WITHOUT a prerelease equals every prerelease of the same numbers ("0.1.28" == "0.1.28-alpha").
// LYNX SHARE builds carry CMake's bare "0.1.28" while their release tag is "v0.1.28-alpha": the running build IS that
// release, so it is neither an update for it nor a version to go back to (under strict semver "0.1.28-alpha" <
// "0.1.28" and Help › "Go back to..." in 0.1.28 reinstalled 0.1.28 itself). Two prereleases still order by semver.
int compare (const Version& a, const Version& b);

// Round 190vr: the release tag of a build: "v" + its (bare) version + "-" + the release stage ("v0.1.34-beta"; no
// suffix when `stage` is empty). Releases up to 0.1.33 were "alpha", 0.1.34 is the first "beta" (CMake's
// LYNX_RELEASE_STAGE). The stage never decides whether a release is newer: the numbers do (compare() above), so an
// installed 0.1.33-alpha (its build says "0.1.33") is offered 0.1.34-beta, and 0.1.34-beta can go back to 0.1.33-alpha.
std::string releaseTag (const std::string& version, const std::string& stage);

// --- releases ---------------------------------------------------------------------------------------------------
struct Asset
{
    std::string name, url; // url = browser_download_url
    std::int64_t size = 0;
    std::string digest; // GitHub's "sha256:<hex>" of the file, when the API gives it (round 190xc)
};

struct Release
{
    std::string tag, name, body, page; // page = html_url
    bool draft = false, prerelease = false;
    std::vector<Asset> assets;
    Version version; // from the tag
};

// The GitHub API's answer for /repos/<o>/<r>/releases (an array) or /releases/<id> (one object). Releases whose tag
// is not a version are dropped. `error` (optional) gets the reason when the text is not that JSON.
std::vector<Release> parseReleases (const std::string& json, std::string* error = nullptr);

// The newest non-draft release newer than `running`, or -1.
int newestIndex (const std::vector<Release>& releases, const Version& running);

// --- crash fixes a release names (round 190xd) --------------------------------------------------------------------
// After a crash the start-up dialog offers the update, and says "fixed in <version>" when a newer release names that
// crash. A release names the crash classes it fixes with lines in its notes (inside an HTML comment, which GitHub does
// not show): "fixes-crash: <version> <frame> [<frame> ...]", e.g. "fixes-crash: 0.1.34 LYNX+0x1eda915 LYNX.exe+0xe6563".
// <version> is the version that crashed (its stage ignored: "0.1.34" = "0.1.34-beta"); a <frame> is a module+offset as
// that version's crash files list it ("N: LYNX.exe+0xe6563"), taken from the crash review (RELEASE-CHECKLIST, Quality
// gates). A frame matches a whole module+offset of the crash text (case-insensitive, never a prefix of a longer offset).
bool fixesCrash (const Release& release, const Version& crashed, const std::string& crashText);
// The release to offer after a crash of `running`: the newest newer non-draft release that names the crash (`named` true),
// else the newest newer one (`named` false); -1 when no newer release is known.
int releaseForCrash (const std::vector<Release>& releases, const Version& running, const std::string& crashText, bool& named);

// --- build flavours ---------------------------------------------------------------------------------------------
enum class Flavour
{
    windowsInstaller, // %LOCALAPPDATA%\Programs\LYNX with the NSIS installer's Uninstall.exe beside LYNX.exe
    windowsPortable,  // the zip (or the bare LYNX.exe)
    store,            // the Microsoft Store (MSIX) package: the Store updates it; LYNX never checks
    macos,
    linuxAppImage,
    linuxTarball,
    unknown
};

struct Facts
{
    std::string os;              // "windows", "macos", "linux"
    bool packaged = false;       // Windows: a package identity (MSIX)
    bool uninstallerBesideExe = false;
    std::string appImagePath;    // Linux: $APPIMAGE when it names an existing file
    std::string forced;          // LYNX_UPDATE_FLAVOUR (tests): a flavourId() name wins over the facts
};

Flavour detectFlavour (const Facts& facts);
const char* flavourId (Flavour); // "installer", "portable", "store", "macos", "appimage", "tarball", "unknown"
Flavour flavourFromId (const std::string& id); // unknown for anything else

// Whether that build looks for updates at all (the Store build never does).
bool checksForUpdates (Flavour);

enum class Method
{
    runInstaller,       // download setup.exe, verify, save the project, run it silently over the install, relaunch
    downloadAndReveal,  // download the zip / dmg to Downloads, verify, show it in the file manager
    openPage,           // open the release page in the browser
    appImageUpdate,     // the new AppImage (appimageupdatetool's zsync, else a download) takes the old one's place
    none
};
Method methodFor (Flavour);

// The Linux packages' architecture in their file names: "aarch64" in an arm64 build, else "x86_64" (round 190oy)
constexpr const char* buildLinuxArch() noexcept
{
#if defined(__aarch64__)
    return "aarch64";
#else
    return "x86_64";
#endif
}

// The asset a flavour uses (index into `assets`), or -1: the installer "*-setup-x64.exe", the portable
// "*-windows-x64.zip", macOS "*.dmg", the AppImage "*-<arch>.AppImage", the tarball "*-linux-<arch>.tar.gz" (arch =
// linuxArch: "x86_64" or "aarch64"; an arm64 build never takes the x86_64 packages, nor the other way round).
int assetFor (Flavour, const std::vector<Asset>& assets, const char* linuxArch = buildLinuxArch());
int checksumsAsset (const std::vector<Asset>& assets); // "SHA256SUMS.txt", or -1

// --- checksums --------------------------------------------------------------------------------------------------
// The lower-case SHA-256 hex of `fileName` in a `sha256sum` listing ("<hex>  <name>" or "<hex> *<name>"), else "".
std::string checksumFor (const std::string& sumsText, const std::string& fileName);
// SHA-256 over a file read in chunks (a 60 MB AppImage is not held in memory twice); same result as sha256Hex.
class Sha256Stream
{
public:
    Sha256Stream();
    void add (const void* data, std::size_t size);
    std::string finish(); // lower-case hex; the object is spent afterwards
private:
    void block (const std::uint8_t* p);
    std::uint32_t h[8];
    std::uint8_t pending[64];
    std::size_t pendingSize = 0;
    std::uint64_t total = 0;
};

// `actual` (any case) equals `expected` and both are 64 hex digits.
bool checksumMatches (const std::string& expected, const std::string& actual);

// --- signed checksums (round 190zt, audit J-updater 7bb084 / I-updateCheck a271b0) ----------------------------------
// SHA256SUMS.txt comes from the same release as the download, so on its own it only catches a damaged download. Since
// 0.1.35 the release also carries SHA256SUMS.txt.minisig, made at release time with the owner's minisign key (Ed25519;
// scripts/release/sign-sums.sh), and LYNX SHARE trusts a checksum only after that signature checks out with the public
// key compiled in here. No signature, a bad one or one from another key: nothing is installed (or, for the tar.gz,
// offered), whatever the checksum says.
//
// The trusted comment (signed too) names the release: "timestamp:<unix>\tfile:SHA256SUMS.txt\ttag:<tag>", and the tag
// must be the release's own, so a genuine SHA256SUMS.txt of an older release can't be passed off as a newer one's.
constexpr const char* releasePublicKey = "RWR95O34LJLpkq7cy7mzSjRuXqqUNw6RGTP7GoG+iqNiVEL0ihMSH4eT"; // key id 92E9922CF8EDE47D
// "SHA256SUMS.txt.minisig" (minisign's own name for it), else "SHA256SUMS.minisig"; -1 when the release has neither
int signatureAsset (const std::vector<Asset>& assets);
// The tag a trusted comment names ("tag:<tag>" among its tab-separated fields), "" when none
std::string signedTag (const std::string& trustedComment);

enum class SumsCheck
{
    ok,
    noSignature,       // the release has no SHA256SUMS.txt.minisig
    badSignatureFile,  // not a minisign signature LYNX reads (or not Ed25519)
    wrongKey,          // signed, but not with LYNX SHARE's key
    badSignature,      // SHA256SUMS.txt (or its trusted comment) was changed after it was signed
    otherRelease,      // a good signature for another release's SHA256SUMS.txt (its trusted comment names another tag)
    noLine             // signed, but SHA256SUMS.txt has no line for the file
};
const char* sumsCheckId (SumsCheck) noexcept; // "ok", "no-signature", "bad-signature-file", "wrong-key", "bad-signature", "other-release", "no-line"

struct SignedChecksum
{
    SumsCheck status = SumsCheck::noSignature;
    std::string expected;       // the file's SHA-256 (lower-case hex) when ok
    std::string trustedComment; // when the signature checked out
};
// Checks `sumsBytes` (SHA256SUMS.txt exactly as downloaded) against `minisigText` (nullptr: the release has none) with
// `publicKey` (base64, default: LYNX SHARE's), that the trusted comment names `tag`, then looks up `fileName`.
SignedChecksum signedChecksumFor (const std::string& sumsBytes, const std::string* minisigText, const std::string& fileName,
                                  const std::string& tag, const std::string& publicKey = releasePublicKey);

// --- release notes ----------------------------------------------------------------------------------------------
struct NoteLine
{
    enum class Kind { heading, bullet, text, blank } kind = Kind::text;
    int level = 0;    // heading: 1..6; bullet: the nesting depth (0 = top)
    std::string text; // without the Markdown marks: links keep their text, images, HTML tags and ** ` go
};
// Markdown as readable lines (headings, bullets, paragraphs; at most one blank line in a row; code fences kept as
// plain text).
std::vector<NoteLine> releaseNotes (const std::string& markdown);
std::string releaseNotesText (const std::vector<NoteLine>&); // the same as plain text ("• " bullets)

// --- settings (updates.txt in the settings folder) --------------------------------------------------------------
struct Settings
{
    bool automatic = true;      // Settings › General › "Check for updates automatically"
    std::string skipped;        // the version the user skipped (✕ on the bar): that one and older stay quiet
    std::int64_t lastCheckMs = 0; // when the release list was last fetched (the cache's age)
    // Round 190gh (B2): the version LYNX SHARE ran before its last update (written by the updater when it applies
    // or saves an update); Help › "Go back to <version>..." offers it. Empty: none recorded (an update made by a
    // version without this field, or none yet).
    std::string previous;
    // Round 190xr (audit I-updateCheck: a silently failed automatic check was invisible until a manual one): when the
    // last automatic check could not reach or read the release list, and why (one line). A good check clears both.
    std::int64_t lastFailMs = 0;
    std::string lastFailure;
    // Round 190zb_b (audit I-updateCheck 5f5fb5 / L-releaseProcess 4cdb7c): the update channel the user chose in Settings ›
    // General › Updates, "stable" or "beta"; empty = never chosen, the build's own channel (defaultChannel below). Written
    // only once the user picks one (an older LYNX ignores the line).
    std::string channel;
};
Settings parseSettings (const std::string& text);
std::string formatSettings (const Settings&);
// (Every version since 0.1.21 reads updates.txt line by line and ignores keys it does not know; "skipped" is read by
// all of them, so a version left by going back is skipped in the older version too.)

// --- update channel (round 190zb_b) ---------------------------------------------------------------------------------
// Stable: only the releases GitHub does not mark as a pre-release. Beta: every release, pre-releases included (what every
// LYNX SHARE up to 0.1.34 offered: all its releases so far are pre-releases, "-alpha" and "-beta").
enum class Channel { stable, beta };
const char* channelId (Channel) noexcept; // "stable", "beta"
// "stable" / "beta" (any case); anything else = nullopt-like: `fallback`
Channel channelFromId (const std::string& id, Channel fallback);
// The channel of a build whose user never chose one. `runningStage` is the build's release stage (CMake's
// LYNX_RELEASE_STAGE: "alpha", "beta", "rc.1"; empty for a final release). A build with a stage IS a pre-release, its user
// installed a test version, so it follows beta (unchanged behaviour for everyone on 0.1.34-beta and older); a final
// build follows stable, so a user on a stable version is never pushed to a beta.
Channel defaultChannel (const std::string& runningStage);
// The channel in force: the user's choice when there is one, else defaultChannel
Channel effectiveChannel (const Settings& settings, const std::string& runningStage);
// Whether `release` belongs to `channel` (drafts never do)
bool onChannel (const Release& release, Channel channel);
// The releases of `channel`, in their order (the update check, the crash dialog's offer; going back is not filtered)
std::vector<Release> releasesOnChannel (std::vector<Release> releases, Channel channel);
// The settings after the user picked `chosen` in Settings: saved only when it differs from the channel in force (so a
// user who never touches it keeps following the build's default, also after a stable release)
Settings withChannel (Settings settings, Channel chosen, const std::string& runningStage);

// Whether the bar shows `release`: a manual check always, an automatic one unless that version (or a newer one)
// was skipped.
bool shouldShow (const Release& release, const Settings& settings, bool manual);

// --- going back (round 190gh, B2) --------------------------------------------------------------------------------
// The release Help › "Go back to <version>..." installs, or -1: the recorded previous version when the list has it and
// it is older than `running`; otherwise the newest non-draft release older than `running` (the version a user most
// likely came from). Releases newer than or equal to `running` are never chosen.
int rollbackIndex (const std::vector<Release>& releases, const Version& running, const std::string& previous);
// The settings after an update from `from` was applied (or its file saved for the user to install): `from` becomes the
// previous version. Nothing changes when `from` is not a version.
Settings afterUpdate (Settings settings, const Version& from);
// The settings after going back from `left`: `left` is skipped, so the automatic check does not offer it again at once
// (Help › Check for updates still does), and the recorded previous version is used up.
Settings afterRollback (Settings settings, const Version& left);
// Round 190hl: only the skip of afterRollback (an already skipped newer version stays). Written BEFORE the Windows
// installer of the older version runs: 0.1.27 and older don't know about going back and never record the skip after
// their restart, so without this their automatic check offered the version just left again at once.
Settings skipLeft (Settings settings, const Version& left);

// --- installing.txt (round 190hl) -------------------------------------------------------------------------------
// The note the Windows installer path leaves in the update folder for the version it installs (read after the
// restart): the version installed, the one it replaced, whether it went back. LYNX SHARE 0.1.27 and older read
// everything after the first "version=" as the version, so "version=" is written LAST (round 190gh wrote it first
// and 0.1.27 said "updated to 0.0.0"); 0.1.28 and newer read the lines in any order.
struct InstallingNote
{
    std::string version, from;
    bool rollback = false;
};
std::string formatInstalling (const InstallingNote&);
InstallingNote parseInstalling (const std::string& text);

// --- the AppImage's note (round 190sr, QUEUE 0.1.33 item 42) -------------------------------------------------------
// The Windows installer path tells the next start what it installed (installing.txt + the helper's result); the AppImage
// had nothing, so after its update there was no "was updated to" bar, and the old copy stayed on disk unmentioned. Once
// the new AppImage is in place the updater writes this note (appimage-update.txt in the settings folder): the version now
// on disk, the one it replaces, whether it went back, and the old copy the user may delete.
// `inPlace` (issue #576, round 193b): the new AppImage has the old one's path and the old copy is "<file>.old"
// (core/AppImageSwap.h). Without it the new AppImage lies beside the old one, which menu entries still start: LYNX SHARE up
// to 0.1.35.1 always left it so, and a folder that can't be written to still does.
struct AppImageNote
{
    std::string version, from, oldCopy;
    bool rollback = false, inPlace = false;
};
std::string formatAppImageNote (const AppImageNote&);
AppImageNote parseAppImageNote (const std::string& text);
// What a start does with the note: `show` the bar (this is the version it names), `keep` it (the version it replaced
// runs: the user started the old copy again before restarting, the new one may still start later), else `drop` it.
enum class AppImageNoteUse { show, keep, drop };
AppImageNoteUse appImageNoteUse (const AppImageNote& note, const Version& running);
// The old copy an AppImage update leaves: "<current>.old" when the new one took its place; `current` itself when `placed`
// (the new AppImage) lies somewhere else. Empty when there is none.
std::string appImageOldCopy (bool inPlace, const std::string& current, const std::string& placed);

// --- leftovers of a newer version (round 190nr) --------------------------------------------------------------------
// Going back runs the OLDER version's installer over the folder, and its uninstall list doesn't know what newer
// versions added (0.1.29 left 0.1.30's licenses\ behind, round 190nk). The helper of the version being left (a copy
// of the NEWER LYNX.exe, --apply-update) removes, after the older installer succeeded, every install-folder entry that
// arrived after the version installed. Add an entry here whenever the installer (resources/installer/LYNX.nsi) gets a
// new top-level file or folder. Names are top-level entries of the install folder.
struct InstallEntry
{
    const char* name;
    const char* since; // the first version whose installer writes it
};
const std::vector<InstallEntry>& installEntries();
// The entries a version older than them doesn't install (empty when `installed` is not valid).
std::vector<std::string> entriesNewerThan (const Version& installed);

// --- keeping the installed version until the new one is in (round 191h-C, audit J-updater bbb0dc) -----------------
// The Windows helper (--apply-update) moves the install folder's own entries aside before the installer runs and puts
// them back when it fails (an exit code other than 0, or no end within its time): the version that was installed keeps
// working. "Its own entries" are the names the installer listed in installed-files.txt (since 0.1.31; one top-level
// name per line, CRLF); a name with a path separator, a drive, "." or ".." is never one (the list is a file in a
// user-writable folder), and without a list the names every installer writes (resources/installer/InstalledFiles.nsh).
std::vector<std::string> ownedInstallNames (const std::string& installedFilesText);

// An automatic check reuses the cached release list for this long (GitHub allows 60 unauthenticated calls an hour
// per address; LYNX started many times a day asks once every few hours).
constexpr std::int64_t cacheLifetimeMs = 3LL * 60 * 60 * 1000;
bool cacheFresh (std::int64_t lastCheckMs, std::int64_t nowMs);

// The GitHub API address of the release list (prereleases included; drafts are only listed for the repository's
// own token, and dropped anyway).
constexpr const char* releasesUrl = "https://api.github.com/repos/Ka1-S/LYNX-SHARE/releases?per_page=10";
constexpr const char* releasesPage = "https://github.com/Ka1-S/LYNX-SHARE/releases";
} // namespace lynx::update
