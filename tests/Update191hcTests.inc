// Round 191h-C (audit J-updater bbb0dc): the Windows helper (--apply-update) keeps the installed version's own entries
// aside before the installer runs and puts them back when it fails; core/UpdateCheck.h ownedInstallNames says which
// entries those are, from the install folder's installed-files.txt (a file in a user-writable folder: only plain
// top-level names count).
#include "core/UpdateCheck.h"

TEST (update191hc_owned_install_names_from_the_installers_list)
{
    using lynx::update::ownedInstallNames;
    // the installer's own list (CRLF, as NSIS writes it), duplicates once
    const auto names = ownedInstallNames ("LYNX.exe\r\nonnxruntime.dll\r\nlicenses\r\nLYNX.exe\r\n  Demo.lynx  \r\n\r\ninstalled-files.txt\r\n");
    CHECK (names == (std::vector<std::string> { "LYNX.exe", "onnxruntime.dll", "licenses", "Demo.lynx", "installed-files.txt" }));
    // never a path, a drive, a wildcard or a name Windows would read as another one
    const auto safe = ownedInstallNames ("..\r\n.\r\n..\\Windows\r\nC:\\x\r\nsub/dir\r\na*b\r\nname.\r\nname \r\n...\r\nLYNX.pdb\r\n");
    CHECK (safe == (std::vector<std::string> { "LYNX.pdb" }));
}

TEST (update191hc_owned_install_names_without_a_list)
{
    using lynx::update::ownedInstallNames;
    // no installed-files.txt (an install older than 0.1.31) or nothing usable in it: what every installer writes
    for (const auto* text : { "", "\r\n\r\n", "../x\r\n" })
    {
        const auto names = ownedInstallNames (text);
        CHECK (names.size() == 15u);
        CHECK (std::find (names.begin(), names.end(), "LYNX.exe") != names.end());
        CHECK (std::find (names.begin(), names.end(), "licenses") != names.end());
        CHECK (std::find (names.begin(), names.end(), "installed-files.txt") != names.end());
        CHECK (std::find (names.begin(), names.end(), "Uninstall.exe") != names.end());
    }
}
