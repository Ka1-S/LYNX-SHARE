#pragma once

// Issue #441 (round 190xm): the macOS build updates in place, as the Windows installer build and the AppImage do — no dmg
// handed to the user. ui/MacUpdateInstall.cpp stages the new app (the dmg checked against SHA256SUMS.txt, mounted
// read-only, its LYNX.app copied beside the installed one, its ad-hoc signature verified, the quarantine flag cleared);
// after "Restart now" and the save prompt, this script (run by /bin/sh, detached) waits for LYNX to end, swaps the two
// bundles (the old one put back when the swap fails), removes the old one and opens the new one with the project.
// No JUCE: tests/Issues190xmUiTests.inc runs the script on Linux with folders standing in for the bundles.

#include <cstdint>
#include <string>

namespace lynx::macupdate
{
struct SwapPlan
{
    std::uint32_t pid = 0;      // the LYNX process to wait for
    std::string staged;         // the new LYNX.app (beside the installed one, same volume: the swap is two renames)
    std::string target;         // the installed LYNX.app
    std::string project;        // reopened ("" = none)
    std::string log;            // the script's output
    std::string openCommand = "/usr/bin/open -n"; // (tests: another command)
    int waitSeconds = 120;      // gives up when LYNX is still running after this
};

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

inline std::string swapScript (const SwapPlan& p)
{
    const auto q = [] (const std::string& s) { return shellQuote (s); };
    const auto old = p.target + ".old";
    std::string s;
    s += "#!/bin/sh\n";
    s += "# LYNX SHARE update (issue #441): swap the app bundle once LYNX has ended, then open the new one\n";
    s += "exec >>" + q (p.log) + " 2>&1\n";
    s += "trap '' HUP\n";
    s += "echo \"$(date): waiting for " + std::to_string (p.pid) + "\"\n";
    s += "i=0\n";
    s += "while kill -0 " + std::to_string (p.pid) + " 2>/dev/null; do\n";
    s += "  i=$((i+1)); if [ $i -gt " + std::to_string (p.waitSeconds * 5) + " ]; then echo 'LYNX did not end: no swap'; exit 1; fi\n";
    s += "  sleep 0.2\n";
    s += "done\n";
    s += "if [ ! -d " + q (p.staged) + " ]; then echo 'no staged app'; exit 1; fi\n";
    s += "rm -rf " + q (old) + "\n";
    s += "if mv " + q (p.target) + " " + q (old) + "; then\n";
    s += "  if mv " + q (p.staged) + " " + q (p.target) + "; then\n";
    s += "    rm -rf " + q (old) + "; echo 'swapped'\n";
    s += "  else\n";
    s += "    echo 'swap failed: the old app goes back'; mv " + q (old) + " " + q (p.target) + "\n";
    s += "  fi\n";
    s += "else\n";
    s += "  echo 'cannot move the installed app: no swap'\n";
    s += "fi\n";
    s += p.openCommand + " " + q (p.target);
    if (! p.project.empty())
        s += " --args " + q (p.project);
    s += "\n";
    return s;
}
} // namespace lynx::macupdate
