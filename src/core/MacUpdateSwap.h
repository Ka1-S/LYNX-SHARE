#pragma once

// Issue #441 (round 190xm): the macOS build updates in place, as the Windows installer build and the AppImage do — no dmg
// handed to the user. ui/MacUpdateInstall.cpp stages the new app (the dmg checked against SHA256SUMS.txt, mounted
// read-only, its LYNX.app copied beside the installed one, its ad-hoc signature verified, the quarantine flag cleared);
// after "Restart now" and the save prompt, this script (run by /bin/sh, detached) waits for LYNX to end, swaps the two
// bundles (the old one put back when the swap fails), removes the old one and opens the new one with the project.
// Round 193d: after an update from 0.1.35 LYNX did not come back (#441). The script now looks whether LYNX really runs, asks again a
// few times, starts the bundle's program itself when `open` does not do it, writes every step to the log, and leaves a
// result for the next start (SwapResult) when something failed. Seen on a Mac with 0.1.35: the script was gone before its first
// line and nothing was swapped: LYNX had written it with Windows' line ends (writeSwapScript), so its shell gave up at the first
// redirection, and what it had to say went nowhere. Now LYNX opens the log for it and hands on nothing else (platform/DetachedProcess.h),
// the shell's own errors land there too, LYNX quits only once the script says that it waits, and LYNX writes the result "not begun"
// itself before that; only the script takes it away.
// Whatever goes wrong, an app that starts has to be left: the staged copy is checked again right before it goes in (another LYNX
// window may be writing it at that moment), and the old app is kept until the new one runs. If the new one doesn't, the old one is
// put back and opened with the project.
// No JUCE: tests/Issues190xmUiTests.inc runs the script on Linux with folders standing in for the bundles.

#include "Utf8Path.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

namespace lynx::macupdate
{
struct SwapPlan
{
    std::uint32_t pid = 0;      // the LYNX process to wait for
    std::string staged;         // the new LYNX.app (beside the installed one, same volume: the swap is two renames)
    std::string target;         // the installed LYNX.app
    std::string project;        // reopened ("" = none)
    std::string log;            // the script's output: LYNX opens it and starts the script with it
    std::string result;         // the result file for the next start ("" = none)
    std::string openCommand = "/usr/bin/open -n"; // (tests: another command)
    std::string checkCommand = "/usr/bin/codesign --verify --deep --strict"; // the staged app is whole, as when it was staged (tests: another)
    // the running programs, "<pid> <program> ..." a line (tests: another). Without a UTF-8 locale ps writes an umlaut in the path as
    // other characters, and LYNX is not found; an app gets no LANG from macOS
    std::string listCommand = "LC_ALL=en_US.UTF-8 /bin/ps -axwwo pid=,command=";
    std::string version;        // of the LYNX that ends ("" = not known): tells whether another window has swapped already
    int waitSeconds = 120;      // gives up when LYNX is still running after this
    int openTries = 3;          // times `open` is asked, then the program itself is started
    int startSeconds = 20;      // for LYNX to show up among the running programs after a try `open` calls good
    int staySeconds = 3;        // and it has to be there still after this (also the wait after a try `open` calls bad)
    int pauseSeconds = 2;       // between the tries: this, then twice this
};

// What the script tells the next start (nothing when all went well: LYNX then runs already)
struct SwapResult
{
    enum class Kind { none, notSwapped, notStarted };
    Kind kind = Kind::none;
    std::string detail; // English, for the log and the message
};

inline SwapResult parseSwapResult (const std::string& text)
{
    SwapResult r;
    const auto end = text.find_first_of ("\r\n");
    const auto line = text.substr (0, end);
    const auto space = line.find (' ');
    const auto word = line.substr (0, space);
    r.kind = word == "not-swapped" ? SwapResult::Kind::notSwapped : word == "not-started" ? SwapResult::Kind::notStarted : SwapResult::Kind::none;
    if (r.kind != SwapResult::Kind::none && space != std::string::npos)
        r.detail = line.substr (space + 1);
    return r;
}

// An app with the quarantine mark, opened from Downloads or straight from the dmg, runs from a read-only copy that macOS makes
// under a random path (App Translocation): what lies beside it is not the user's app
inline bool isTranslocated (const std::string& path) { return path.find ("/AppTranslocation/") != std::string::npos; }

// What LYNX leaves before it quits: still there at the next start = the script never got to work
inline const char* swapNotBegun = "not-swapped the update did not begin after LYNX closed";

// The version of a LYNX bundle from its Contents/Info.plist (XML, as CMake writes it); "" = not a LYNX bundle, or not readable
inline std::string lynxBundleVersion (const std::string& plist)
{
    const auto value = [&plist] (const std::string& key) -> std::string {
        const auto k = "<key>" + key + "</key>";
        auto at = plist.find (k);
        if (at == std::string::npos)
            return {};
        at = plist.find_first_not_of (" \t\r\n", at + k.size());
        if (at == std::string::npos || plist.compare (at, 8, "<string>") != 0)
            return {};
        const auto end = plist.find ("</string>", at);
        return end == std::string::npos ? std::string() : plist.substr (at + 8, end - at - 8);
    };
    return value ("CFBundleIdentifier") == "com.ka1-s.lynx" ? value ("CFBundleShortVersionString") : std::string();
}

// A word for /bin/sh: in single quotes, a quote inside as '\''
inline std::string shellQuote (const std::string& s)
{
    std::string out = "'";
    for (const auto ch : s)
        out += ch == '\'' ? std::string ("'\\''") : std::string (1, ch);
    return out + "'";
}

// The staged copy's name beside the installed app ("<target>.update")
inline std::string stagedPathFor (const std::string& target) { return target + ".update"; }

// The script's first words in the log. LYNX quits only once they are there: a script that never got to work leaves LYNX open
inline std::string waitingLine (std::uint32_t pid) { return "waiting for " + std::to_string (pid) + " to end"; }

// Whether the log has them, past its first `from` bytes (what older updates wrote)
inline bool scriptWaits (const std::string& log, std::int64_t from, std::uint32_t pid)
{
    std::ifstream in (upath::fromUtf8 (log), std::ios::binary);
    in.seekg ((std::streamoff) from);
    const std::string text { std::istreambuf_iterator<char> (in), {} };
    return text.find (waitingLine (pid) + "\n") != std::string::npos;
}

inline std::string swapScript (const SwapPlan& p)
{
    const auto n = [] (int v) { return std::to_string (v); };
    std::string s;
    s += "#!/bin/sh\n";
    s += "# LYNX SHARE update (issue #441): swap the app bundle once LYNX has ended, then open the new one\n";
    s += "trap '' HUP\n";
    s += "echo '" + waitingLine (p.pid) + "'\n"; // (nothing before it starts another program: LYNX waits for this line)
    s += "pid=" + std::to_string (p.pid) + "\n";
    s += "staged=" + shellQuote (p.staged) + "\n";
    s += "target=" + shellQuote (p.target) + "\n";
    s += "project=" + shellQuote (p.project) + "\n";
    s += "result=" + shellQuote (p.result) + "\n";
    s += "version=" + shellQuote (p.version) + "\n";
    s += "program=\"$target/Contents/MacOS/LYNX\"\nreal=\"$program\"\n";
    s += R"sh(say() { echo "$(date '+%Y-%m-%d %H:%M:%S') $*"; }
tell() { say "$*"; if [ -n "$result" ]; then echo "$*" > "$result"; fi; }
# the LYNX processes of this bundle, "<pid> " each: the program's path compared as text, whatever is in it
running() {
  )sh" + p.listCommand + R"sh( | while read -r p c; do
    case "$c" in "$program"|"$program "*|"$real"|"$real "*) printf '%s ' "$p";; esac
  done
}
# another window of LYNX may be running from the same bundle: only a process that wasn't there before counts
fresh() {
  for p in $(running); do
    case " $before " in *" $p "*) ;; *) echo "$p"; return 0;; esac
  done
  return 1
}
# started <seconds>: a new LYNX process shows up within them, and stays
started() {
  i=0
  until new=$(fresh); do
    i=$((i+1)); if [ $i -gt "$1" ]; then say "no new LYNX process after $1 s"; return 1; fi
    sleep 1
  done
  sleep )sh" + n (p.staySeconds) + R"sh(
  if again=$(fresh); then say "LYNX runs (process $again)"; return 0; fi
  say "LYNX started (process $new) and ended again"; return 1
}
# opens the app at $target (with the project) until a new LYNX process stays: `open` a few times, then the program itself
launch() {
  real="$(cd "$target/Contents/MacOS" 2>/dev/null && pwd -P)/LYNX"
  before=$(running)
  try=0
  while [ $try -lt )sh" + n (p.openTries) + R"sh( ]; do
    try=$((try+1))
    if [ -n "$project" ]; then
      )sh" + p.openCommand + R"sh( "$target" --args "$project"
    else
      )sh" + p.openCommand + R"sh( "$target"
    fi
    code=$?
    say "open, try $try: exit code $code"
    if [ $code = 0 ]; then wait=)sh" + n (p.startSeconds) + R"sh(; else wait=)sh" + n (p.staySeconds) + R"sh(; fi
    if started $wait; then return 0; fi
    sleep $((try*)sh" + n (p.pauseSeconds) + R"sh())
  done
  say "starting the program itself"
  if [ -n "$project" ]; then
    "$program" "$project" >/dev/null 2>&1 &
  else
    "$program" >/dev/null 2>&1 &
  fi
  started )sh" + n (p.startSeconds) + R"sh(
}
# another LYNX window was open with the same update ready and has swapped already: LYNX there, of another version than the one that ended
already() {
  plist="$target/Contents/Info.plist"
  [ -n "$version" ] && grep -qF '<string>com.ka1-s.lynx</string>' "$plist" 2>/dev/null && ! grep -qF "<string>$version</string>" "$plist"
}
i=0
while kill -0 "$pid" 2>/dev/null; do
  i=$((i+1)); if [ $i -gt )sh" + n (p.waitSeconds * 5) + R"sh( ]; then tell "not-swapped LYNX did not end"; exit 1; fi
  sleep 0.2
done
# whatever happens to the swap, LYNX has ended: it is opened again, the version from before if need be
swapped=0
if [ ! -d "$staged" ]; then
  if already; then say "another LYNX has installed the update"; if [ -n "$result" ]; then rm -f "$result"; fi
  else tell "not-swapped the new app is missing"; fi
elif ! )sh" + p.checkCommand + R"sh( "$staged"; then
  tell "not-swapped the new app is not complete"
elif rm -rf "$target.old"; [ ! -e "$target.old" ] && mv "$target" "$target.old"; then
  if mv "$staged" "$target"; then
    swapped=1; say "swapped"
    if [ -n "$result" ]; then rm -f "$result"; fi
  else
    mv "$target.old" "$target"; tell "not-swapped the new app could not be moved in, the old one is back"
  fi
else
  tell "not-swapped the installed app could not be moved"
fi
if launch; then
  if [ $swapped = 1 ]; then rm -rf "$target.old"; exit 0; fi
  exit 1
fi
[ $swapped = 1 ] || exit 1
# the new version doesn't run: the old one goes back in. Not under a new LYNX that came up after all
if fresh >/dev/null; then say "LYNX runs after all"; rm -rf "$target.old"; exit 0; fi
rm -rf "$target.failed"
if [ ! -e "$target.failed" ] && mv "$target" "$target.failed"; then
  if mv "$target.old" "$target"; then
    tell "not-swapped the new version did not start"
    rm -rf "$target.failed"
    launch
    exit 1
  fi
  mv "$target.failed" "$target"
fi
tell "not-started LYNX did not start"
exit 1
)sh";
    return s;
}

// The script as the file /bin/sh gets, byte for byte: juce::File::replaceWithText made Windows' line ends of it, and the shell read
// "2>&1<CR>" (issue #441). LYNX, scripts/ci-mac-swap.sh and the tests all write it here. false: it can't be written.
// Under a second name first, then renamed: another window's script of the same name may be running, and its shell reads on in its file
inline bool writeSwapScript (const std::string& file, const SwapPlan& p)
{
    const auto beside = file + "." + std::to_string (p.pid);
    std::ofstream out (upath::fromUtf8 (beside), std::ios::binary | std::ios::trunc);
    out << swapScript (p);
    out.close();
    std::error_code failed;
    if (! out.fail())
        std::filesystem::rename (upath::fromUtf8 (beside), upath::fromUtf8 (file), failed);
    if (! out.fail() && ! failed)
        return true;
    std::error_code ignored;
    std::filesystem::remove (upath::fromUtf8 (beside), ignored);
    return false;
}
} // namespace lynx::macupdate
