// Round 190vr: LYNX SHARE leaves alpha; 0.1.34 is the first beta (tag v0.1.34-beta, files LYNX-0.1.34-beta-...).
// The update check, going back, the skip, the asset names and the AppImage note must take the change of stage in their
// stride: an installed 0.1.33-alpha (its build says "0.1.33") is offered 0.1.34-beta, 0.1.34-beta is offered
// 0.1.35-beta, and 0.1.34 goes back to 0.1.33-alpha. compare() is the code 0.1.33 shipped (round 190hl's rule, unchanged
// since 0.1.28.1), so these checks hold for the released updater too (the real test: /mnt/e/lynx-work/beta034_190vr).
#include "core/UpdateCheck.h"
#include "core/ProjectSafety.h"

namespace vr190
{
// the release list as 0.1.34-beta's day will show it (newest first), with 0.1.35's draft
const char* releasesJson = R"json([
  {"tag_name":"v0.1.35-beta","draft":true,"prerelease":true,"assets":[]},
  {"tag_name":"v0.1.34-beta","draft":false,"prerelease":true,"assets":[
     {"name":"LYNX-0.1.34-beta-aarch64.AppImage","size":1,"browser_download_url":"https://d/LYNX-0.1.34-beta-aarch64.AppImage"},
     {"name":"LYNX-0.1.34-beta-aarch64.AppImage.zsync","size":1,"browser_download_url":"https://d/LYNX-0.1.34-beta-aarch64.AppImage.zsync"},
     {"name":"LYNX-0.1.34-beta-linux-aarch64.tar.gz","size":1,"browser_download_url":"https://d/LYNX-0.1.34-beta-linux-aarch64.tar.gz"},
     {"name":"LYNX-0.1.34-beta-linux-x86_64.tar.gz","size":1,"browser_download_url":"https://d/LYNX-0.1.34-beta-linux-x86_64.tar.gz"},
     {"name":"LYNX-0.1.34-beta-macos-universal.dmg","size":1,"browser_download_url":"https://d/LYNX-0.1.34-beta-macos-universal.dmg"},
     {"name":"LYNX-0.1.34-beta-setup-x64.exe","size":1,"browser_download_url":"https://d/LYNX-0.1.34-beta-setup-x64.exe"},
     {"name":"LYNX-0.1.34-beta-store.msix","size":1,"browser_download_url":"https://d/LYNX-0.1.34-beta-store.msix"},
     {"name":"LYNX-0.1.34-beta-windows-x64.zip","size":1,"browser_download_url":"https://d/LYNX-0.1.34-beta-windows-x64.zip"},
     {"name":"LYNX-0.1.34-beta-x86_64.AppImage","size":1,"browser_download_url":"https://d/LYNX-0.1.34-beta-x86_64.AppImage"},
     {"name":"LYNX-0.1.34-beta-x86_64.AppImage.zsync","size":1,"browser_download_url":"https://d/LYNX-0.1.34-beta-x86_64.AppImage.zsync"},
     {"name":"LYNX-Plugins-0.1.34-beta-win-x64.7z","size":1,"browser_download_url":"https://d/LYNX-Plugins-0.1.34-beta-win-x64.7z"},
     {"name":"SHA256SUMS.txt","size":1,"browser_download_url":"https://d/SHA256SUMS.txt"}]},
  {"tag_name":"v0.1.33-alpha","draft":false,"prerelease":true,"assets":[]},
  {"tag_name":"v0.1.32-alpha","draft":false,"prerelease":true,"assets":[]},
  {"tag_name":"v0.1.31.2-alpha","draft":false,"prerelease":true,"assets":[]},
  {"tag_name":"v0.1.31-alpha","draft":false,"prerelease":true,"assets":[]}
])json";

std::string at (const std::vector<lynx::update::Release>& list, int i)
{
    return i >= 0 ? list[(std::size_t) i].version.text() : std::string ("none");
}
} // namespace vr190

TEST (beta190vr_versions_order_across_the_stage_change)
{
    using namespace lynx::update;
    auto cmp = [] (const char* a, const char* b) { return compare (parseVersion (a), parseVersion (b)); };
    const auto beta = parseVersion ("v0.1.34-beta");
    CHECK (beta.valid && beta.patch == 34 && beta.pre.size() == 1 && beta.pre[0] == "beta" && beta.text() == "0.1.34-beta");
    // the numbers decide, in both directions and whatever the stages
    CHECK (cmp ("0.1.33-alpha", "0.1.34-beta") < 0 && cmp ("0.1.34-beta", "0.1.33-alpha") > 0);
    CHECK (cmp ("0.1.33", "0.1.34-beta") < 0 && cmp ("0.1.34-beta", "0.1.33") > 0);   // the installed 0.1.33's build
    CHECK (cmp ("0.1.34-beta", "0.1.35-beta") < 0 && cmp ("0.1.35-beta", "0.1.34-beta") > 0);
    CHECK (cmp ("0.1.34", "0.1.35-beta") < 0 && cmp ("0.1.34-beta", "0.1.35-alpha") < 0);
    CHECK (cmp ("0.1.31.2-alpha", "0.1.34-beta") < 0 && cmp ("0.1.34.1-beta", "0.1.34-beta") > 0);
    CHECK (cmp ("0.1.34.1-beta", "0.1.35-beta") < 0 && cmp ("0.1.33.9-alpha", "0.1.34") < 0);
    // a build is its own tag, whatever the stage ("0.1.34" == "v0.1.34-beta"): no update to itself, no going back to itself
    CHECK (cmp ("0.1.34", "0.1.34-beta") == 0 && cmp ("0.1.34-beta", "0.1.34") == 0);
    // same numbers, two stages: semver ("alpha" < "beta"; an unlikely pair, but it orders)
    CHECK (cmp ("0.1.34-alpha", "0.1.34-beta") < 0 && cmp ("0.1.34-beta", "0.1.34-beta.2") < 0);
    // the tag of a build
    CHECK (releaseTag ("0.1.34", "beta") == "v0.1.34-beta" && releaseTag ("0.1.33", "alpha") == "v0.1.33-alpha");
    CHECK (releaseTag (" 0.1.34.1 ", "beta") == "v0.1.34.1-beta" && releaseTag ("1.0.0", "") == "v1.0.0");
    CHECK (compare (parseVersion (releaseTag ("0.1.34", "beta")), parseVersion ("0.1.34")) == 0);
    // the projects' "savedBy" stamp (bare numbers; a suffix never counts)
    CHECK (lynx::safety::compareVersions ("0.1.34-beta", "0.1.33-alpha") > 0 && lynx::safety::compareVersions ("0.1.34", "0.1.34-beta") == 0);
    CHECK (lynx::safety::savedByNewerVersion ("0.1.34", "0.1.33") && ! lynx::safety::savedByNewerVersion ("0.1.33", "0.1.34"));
}

TEST (beta190vr_update_check_offers_the_beta_and_goes_back_to_the_alpha)
{
    using namespace lynx::update;
    const auto releases = parseReleases (vr190::releasesJson);
    CHECK (releases.size() == 6);
    if (releases.size() != 6)
        return;
    // 0.1.33 (the released alpha, "0.1.33" in its build) and older are offered 0.1.34-beta; the draft is never offered
    for (const char* running : { "0.1.33", "0.1.33-alpha", "0.1.32", "0.1.31.2", "0.1.27" })
        CHECK (vr190::at (releases, newestIndex (releases, parseVersion (running))) == "0.1.34-beta");
    // 0.1.34 itself is up to date
    CHECK (newestIndex (releases, parseVersion ("0.1.34")) < 0);
    // ... until 0.1.35-beta is published
    auto later = releases;
    later[0].draft = false;
    CHECK (vr190::at (later, newestIndex (later, parseVersion ("0.1.34"))) == "0.1.35-beta");
    CHECK (vr190::at (later, newestIndex (later, parseVersion ("0.1.33"))) == "0.1.35-beta");
    CHECK (newestIndex (later, parseVersion ("0.1.35")) < 0);

    // Help › "Go back to <version>...": 0.1.34 goes back to 0.1.33-alpha (the previous version recorded by the update in
    // any of its forms, or none recorded); 0.1.35-beta goes back to 0.1.34-beta
    for (const char* previous : { "", "0.1.33", "0.1.33-alpha", "v0.1.33-alpha" })
        CHECK (vr190::at (releases, rollbackIndex (releases, parseVersion ("0.1.34"), previous)) == "0.1.33-alpha");
    CHECK (vr190::at (releases, rollbackIndex (releases, parseVersion ("0.1.34"), "0.1.32")) == "0.1.32-alpha");
    CHECK (vr190::at (later, rollbackIndex (later, parseVersion ("0.1.35"), "")) == "0.1.34-beta");
    CHECK (vr190::at (later, rollbackIndex (later, parseVersion ("0.1.35"), "0.1.34")) == "0.1.34-beta");
    // the update from 0.1.33 records "0.1.33", which Go back finds as 0.1.33-alpha
    const auto recorded = afterUpdate ({}, parseVersion ("0.1.33"));
    CHECK (recorded.previous == "0.1.33");
    CHECK (vr190::at (releases, rollbackIndex (releases, parseVersion ("0.1.34"), recorded.previous)) == "0.1.33-alpha");

    // the skip (✕ on the bar): an alpha skipped earlier doesn't hide the beta; the skipped beta stays quiet until a newer one
    Settings s;
    s.skipped = "0.1.33-alpha";
    CHECK (shouldShow (releases[1], s, false));
    s.skipped = "0.1.34-beta";
    CHECK (! shouldShow (releases[1], s, false) && shouldShow (releases[1], s, true));
    s.skipped = "0.1.34"; // (a bare skip, as going back writes it from a build's version)
    CHECK (! shouldShow (releases[1], s, false));
    CHECK (shouldShow (later[0], s, false));
    // going back from 0.1.34 to 0.1.33-alpha skips 0.1.34 in the alpha too ("skipped" is read by every version)
    const auto left = afterRollback ({}, parseVersion ("0.1.34"));
    CHECK (left.skipped == "0.1.34" && left.previous.empty());
    CHECK (! shouldShow (releases[1], parseSettings (formatSettings (left)), false));
}

TEST (beta190vr_every_flavour_finds_its_beta_file)
{
    using namespace lynx::update;
    const auto releases = parseReleases (vr190::releasesJson);
    CHECK (releases.size() == 6);
    if (releases.size() != 6)
        return;
    const auto& assets = releases[1].assets;
    auto name = [&] (Flavour f, const char* arch = "x86_64") { const auto i = assetFor (f, assets, arch); return i >= 0 ? assets[(std::size_t) i].name : std::string ("none"); };
    CHECK (name (Flavour::windowsInstaller) == "LYNX-0.1.34-beta-setup-x64.exe");
    CHECK (name (Flavour::windowsPortable) == "LYNX-0.1.34-beta-windows-x64.zip");
    CHECK (name (Flavour::macos) == "LYNX-0.1.34-beta-macos-universal.dmg");
    CHECK (name (Flavour::linuxAppImage) == "LYNX-0.1.34-beta-x86_64.AppImage");
    CHECK (name (Flavour::linuxAppImage, "aarch64") == "LYNX-0.1.34-beta-aarch64.AppImage");
    CHECK (name (Flavour::linuxTarball) == "LYNX-0.1.34-beta-linux-x86_64.tar.gz");
    CHECK (name (Flavour::linuxTarball, "aarch64") == "LYNX-0.1.34-beta-linux-aarch64.tar.gz");
    CHECK (checksumsAsset (assets) >= 0 && assets[(std::size_t) checksumsAsset (assets)].name == "SHA256SUMS.txt");
    // the Store build never checks (the Store updates it); the methods don't depend on the stage
    CHECK (! checksForUpdates (Flavour::store) && methodFor (Flavour::windowsInstaller) == Method::runInstaller);

    // the AppImage's note after 0.1.33-alpha -> 0.1.34-beta: shown by 0.1.34, kept while the old 0.1.33 copy runs
    AppImageNote note;
    note.version = "0.1.34-beta";
    note.from = "0.1.33";
    note.oldCopy = "/home/u/Apps/LYNX-0.1.33-alpha-x86_64.AppImage";
    const auto back = parseAppImageNote (formatAppImageNote (note));
    CHECK (back.version == "0.1.34-beta" && back.from == "0.1.33" && back.oldCopy == note.oldCopy);
    CHECK (appImageNoteUse (back, parseVersion ("0.1.34")) == AppImageNoteUse::show);
    CHECK (appImageNoteUse (back, parseVersion ("0.1.33")) == AppImageNoteUse::keep);
    CHECK (appImageOldCopy (false, "/a/LYNX-0.1.33-alpha-x86_64.AppImage", "/a/LYNX-0.1.34-beta-x86_64.AppImage") == "/a/LYNX-0.1.33-alpha-x86_64.AppImage");
    // the Windows installer's note: written by 0.1.34's helper, read by 0.1.34 after the restart
    InstallingNote inst;
    inst.version = "0.1.34-beta";
    inst.from = "0.1.33";
    const auto read = parseInstalling (formatInstalling (inst));
    CHECK (read.version == "0.1.34-beta" && read.from == "0.1.33" && ! read.rollback);
    // going back from 0.1.34 to 0.1.33-alpha removes what only newer installers wrote: the stage changes nothing there
    CHECK (entriesNewerThan (parseVersion ("0.1.33-alpha")) == entriesNewerThan (parseVersion ("0.1.33")));
    CHECK (entriesNewerThan (parseVersion ("0.1.34-beta")) == entriesNewerThan (parseVersion ("0.1.34")));
}
