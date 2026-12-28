// Round 190zb_b (0.1.35 audit: crash offers, update channel, load log, settings transfer, changed defaults, safe start,
// cache view): the pure parts.
#include "core/UpdateCheck.h"

namespace
{
lynx::update::Release release190zbb (const char* tag, bool prerelease, bool draft = false)
{
    lynx::update::Release r;
    r.tag = tag;
    r.prerelease = prerelease;
    r.draft = draft;
    r.version = lynx::update::parseVersion (tag);
    return r;
}
} // namespace

TEST (update190zbb_channel_default_follows_the_build_stage)
{
    using namespace lynx::update;
    // a "-beta" / "-alpha" build is a pre-release itself: Beta, as every LYNX SHARE before (all releases offered)
    CHECK (defaultChannel ("beta") == Channel::beta);
    CHECK (defaultChannel ("alpha") == Channel::beta);
    CHECK (defaultChannel ("rc.1") == Channel::beta);
    // a final release never gets pushed to a beta
    CHECK (defaultChannel ("") == Channel::stable);
    CHECK (defaultChannel ("  ") == Channel::stable);
    Settings s;
    CHECK (effectiveChannel (s, "beta") == Channel::beta);
    s.channel = "stable";
    CHECK (effectiveChannel (s, "beta") == Channel::stable);
    s.channel = "beta";
    CHECK (effectiveChannel (s, "") == Channel::beta);
    CHECK (channelFromId ("STABLE", Channel::beta) == Channel::stable);
    CHECK (channelFromId ("nightly", Channel::beta) == Channel::beta);
}

TEST (update190zbb_channel_saved_only_when_changed)
{
    using namespace lynx::update;
    Settings s;
    // the build's own channel picked again: nothing written
    CHECK (withChannel (s, Channel::beta, "beta").channel.empty());
    CHECK (formatSettings (withChannel (s, Channel::beta, "beta")).find ("channel=") == std::string::npos);
    // a different one: written, and read back
    const auto stable = withChannel (s, Channel::stable, "beta");
    CHECK (stable.channel == "stable");
    const auto text = formatSettings (stable);
    CHECK (text.find ("channel=stable\n") != std::string::npos);
    CHECK (parseSettings (text).channel == "stable");
    // back to beta: written (it differs from the choice in force)
    CHECK (withChannel (stable, Channel::beta, "beta").channel == "beta");
    // junk is ignored
    CHECK (parseSettings ("automatic=1\nchannel=nightly\n").channel.empty());
}

TEST (update190zbb_stable_channel_never_offers_a_prerelease)
{
    using namespace lynx::update;
    std::vector<Release> list { release190zbb ("v0.1.36-beta", true), release190zbb ("v0.1.35", false), release190zbb ("v0.1.37", false, true) };
    const auto running = parseVersion ("0.1.34");
    const auto stable = releasesOnChannel (list, Channel::stable);
    CHECK (stable.size() == 1);
    CHECK (stable[0].tag == "v0.1.35");
    const auto beta = releasesOnChannel (list, Channel::beta);
    CHECK (beta.size() == 2); // (the draft never)
    CHECK (beta[(std::size_t) newestIndex (beta, running)].tag == "v0.1.36-beta");
    CHECK (stable[(std::size_t) newestIndex (stable, running)].tag == "v0.1.35");
    // only pre-releases out (today's GitHub list): Stable offers nothing
    std::vector<Release> today { release190zbb ("v0.1.34-beta", true), release190zbb ("v0.1.33-alpha", true) };
    CHECK (newestIndex (releasesOnChannel (today, Channel::stable), parseVersion ("0.1.32")) < 0);
    CHECK (newestIndex (releasesOnChannel (today, Channel::beta), parseVersion ("0.1.32")) == 0);
}

#include "core/SandboxOffer.h"

TEST (sandbox190zbb_offer_after_a_crash_in_a_plugin)
{
    using namespace lynx::sandboxoffer;
    // a crash inside a plugin's code, the crash-prone extra on (the default): it runs apart anyway, so only the one-time
    // "every plugin" choice is offered
    Facts f;
    f.crashedPlugin = "Serum 2";
    auto o = decide (f);
    CHECK (o.plugin == "Serum 2");
    CHECK (! o.offerPlugin && o.separateAnyway && o.offerEvery && o.any());
    // the extra off: the plugin itself is offered too
    f.crashProneOn = false;
    o = decide (f);
    CHECK (o.offerPlugin && ! o.separateAnyway && o.offerEvery);
    // the "every plugin" offer is made once per profile
    f.everyOfferMade = true;
    o = decide (f);
    CHECK (o.offerPlugin && ! o.offerEvery);
    // on the user's list already: nothing about the plugin
    f.alwaysSeparate = true;
    o = decide (f);
    CHECK (! o.offerPlugin && ! o.any());
    // every plugin runs apart already: no offer at all
    Facts all;
    all.crashedPlugin = "Vital";
    all.sandboxOn = true;
    CHECK (! decide (all).any() && decide (all).plugin.empty());
    // no plugin to blame: nothing
    Facts none;
    CHECK (! decide (none).any());
    none.crashedPlugin = "?";
    CHECK (! decide (none).any());
}

TEST (sandbox190zbb_editor_crash_keeps_its_offer_and_vst2_gets_a_line)
{
    using namespace lynx::sandboxoffer;
    // an editor that was opening: offered as before (round 157a), the extra on or not; the editor wins over the module
    Facts f;
    f.editorPlugin = "Old Synth";
    f.crashedPlugin = "OldSynth";
    f.format = "VST";
    const auto o = decide (f);
    CHECK (o.plugin == "Old Synth");
    CHECK (o.offerPlugin && o.offerEvery && o.vst2);
    f.format = "VST3";
    CHECK (! decide (f).vst2);
    // the format from the session's plugin lines (name|vendor|format|version[|separate process])
    const std::vector<std::string> lines { "Serum 2|Xfer Records|VST3|2.0.1", "old synth|Someone|VST|1.2|separate process" };
    CHECK (formatOf (lines, "Old Synth") == "VST");
    CHECK (formatOf (lines, "Serum 2") == "VST3");
    CHECK (formatOf (lines, "Vital").empty());
    CHECK (formatOf ({ "broken" }, "broken").empty());
}

#include "core/SettingsTransfer.h"

// Round 192a: what this computer's crashes left behind is not in an export of the settings
TEST (settingstransfer192a_the_crash_lists_stay_on_this_computer)
{
    for (const auto* name : { "crashed-plugins.txt", "open-at-the-end.txt", "sandbox-offer.txt", "Open-At-The-End.txt" })
        CHECK (! lynx::settingstransfer::exportable (name, false));
    CHECK (lynx::settingstransfer::exportable ("ui-options.txt", false)); // (the user's own settings are)
}

// Round 192a (issue #556): a plugin whose window was merely open when the session ended is offered, not ticked
TEST (sandboxoffer192a_an_open_window_is_no_crash)
{
    using namespace lynx::sandboxoffer;
    Facts f;
    f.editorPlugin = "Melodyne";
    f.onlyOpen = true;
    CHECK (decide (f).offerPlugin && ! decide (f).ticked && ! suspected (f));
    f.openLastTime = true;
    CHECK (decide (f).offerPlugin && decide (f).ticked && suspected (f));
    f.openLastTime = false;
    f.crashedPlugin = "melodyne"; // (the crash was in its own code)
    CHECK (decide (f).ticked && suspected (f));
    f.crashedPlugin = "Another";
    CHECK (! decide (f).ticked && ! suspected (f));
    f.onlyOpen = false; // (it was opening, or had crashed before)
    CHECK (decide (f).ticked && suspected (f));
    Facts crash; // (no window at all: the plugin the crash was in)
    crash.crashedPlugin = "Serum 2";
    crash.crashProneOn = false;
    CHECK (decide (crash).offerPlugin && decide (crash).ticked);
    CHECK (sameName ("Ab", "aB") && ! sameName ("Ab", "Abc") && ! sameName ("Ab", "Ac"));
}

#include "core/StartupGuard.h"

TEST (safestart190zbb_a_crash_after_the_start_finished_is_told_apart)
{
    using namespace lynx::startupguard;
    const std::string header = "LYNX SHARE 0.1.35\nstartupSteps=1\n";
    // finished its start, then crashed while the user worked: a normal start that offers a plugin-free open
    CHECK (endedAfterStartFinished (header, { "window shown", std::string (finishedStep), "opening the editor of X" }));
    CHECK (decide (false, header, { std::string (finishedStep) }) == Why::none);
    // ended before its start finished: the safe start's case, not this one
    CHECK (! endedAfterStartFinished (header, { "window shown" }));
    // an older LYNX's session (no header line) cannot tell
    CHECK (! endedAfterStartFinished ("LYNX SHARE 0.1.33\n", { std::string (finishedStep) }));
    CHECK (! endedAfterStartFinished ("", {}));
}

#include "core/SettingsTransfer.h"

TEST (settings190zbb_export_takes_settings_not_caches_or_secrets)
{
    using namespace lynx::settingstransfer;
    for (const auto* yes : { "ui-options.txt", "keys.json", "language.txt", "midi-settings.txt", "plugin-favourites.txt", "sandbox.txt", "theme.txt",
                             "export-presets.txt", "drum-default-pad.lynx", "crash-reports.txt" })
        CHECK (exportable (yes, false));
    for (const auto* no : { "plugins.xml", "audio-device.xml", "update-cache.json", "updates.txt", "plugin-bits.txt", "browser-index.txt", "load.log",
                            "crash-history.log", "scan-misses.txt", "session-running-12.txt", "recentes.txt", "remote-control.txt", "api-token.txt",
                            "LICENSE.txt", "my-password.json", ".hidden.txt", "settings-import-done.txt", "lynx-settings.txt", "browser-similar.idx" })
        CHECK (! exportable (no, false));
    for (const auto* yes : { "Presets", "Themes", "Controllers", "layouts", "Windows" })
        CHECK (exportable (yes, true));
    for (const auto* no : { "autosave", "sessions", "crash-reports", "models", "tools", "control", "Plugins", "settings-import-pending",
                            "Settings before the clean start 2026-12-01 10-00" })
        CHECK (! exportable (no, true));
}

TEST (settings190zbb_import_never_leaves_the_settings_folder)
{
    using namespace lynx::settingstransfer;
    CHECK (importablePath ("ui-options.txt"));
    CHECK (importablePath ("Presets/Fruity Reeverb/Hall.fst"));
    CHECK (importablePath ("Themes\\Dark\\theme.txt"));
    CHECK (! importablePath ("../ui-options.txt"));
    CHECK (! importablePath ("Presets/../../evil.txt"));
    CHECK (! importablePath ("/etc/passwd"));
    CHECK (! importablePath ("C:/Windows/evil.txt"));
    CHECK (! importablePath ("\\\\server\\share\\x.txt"));
    CHECK (! importablePath ("Presets//x.txt"));
    CHECK (! importablePath ("plugins.xml"));
    CHECK (! importablePath ("control/connection.json"));
    CHECK (! importablePath ("autosave/recovered.lynx"));
    CHECK (! importablePath (""));
}

TEST (settings190zbb_manifest_and_pending_note_round_trip)
{
    using namespace lynx::settingstransfer;
    std::string version;
    const auto m = manifest ("0.1.35", "Windows 11", "2026-12-14T10:00:00", 42);
    CHECK (isManifest (m, &version) && version == "0.1.35");
    CHECK (isManifest ("LYNX SHARE settings\r\nversion=0.1.36\r\n", &version) && version == "0.1.36");
    CHECK (! isManifest ("PK\x03\x04 something else"));
    Pending p;
    p.pid = 4242;
    p.processStart = 133456789012345678ull;
    p.from = "LYNX SHARE settings 2026-12-14.zip";
    const auto back = parsePending (formatPending (p));
    CHECK (back.pid == p.pid && back.processStart == p.processStart && back.from == p.from);
    CHECK (parsePending ("pid=abc\n").pid == 0);
    CHECK (beforeImportFolder ("2026-12-14 10-30") == "Settings before the import 2026-12-14 10-30");
}

#include "core/ChangedDefaults.h"

TEST (defaults190zbb_changed_defaults_once_per_version)
{
    using namespace lynx::extras;
    const std::set<std::string> none;
    // from 0.1.33 to 0.1.35: what turned on in 0.1.34 and 0.1.35, not 0.1.33's own
    const auto fromOld = changedDefaults ("0.1.33", "0.1.35", none);
    const auto has = [] (const std::vector<std::string_view>& v, std::string_view id) { return std::find (v.begin(), v.end(), id) != v.end(); };
    CHECK (has (fromOld, "audio.autoWarpDropClipLaunch")); // 0.1.34
    CHECK (has (fromOld, "plugins.crashProneSeparate"));   // 0.1.35
    CHECK (has (fromOld, "mixer.loudnessSimple"));         // 0.1.35
    CHECK (! has (fromOld, "playlist.pinnedTracks"));      // 0.1.33: the user had it already
    // the same version again: nothing (once per version)
    CHECK (changedDefaults ("0.1.35", "0.1.35", none).empty());
    // a stage suffix makes no difference
    CHECK (changedDefaults ("0.1.35-beta", "0.1.35", none).empty());
    // an extra the user set keeps the user's choice: not listed
    std::set<std::string> set { "plugins.crashProneSeparate" };
    CHECK (! has (changedDefaults ("0.1.34", "0.1.35", set), "plugins.crashProneSeparate"));
    // a profile from before defaults-seen.txt: only the running version's own list
    const auto unknown = changedDefaults ("", "0.1.35", none);
    CHECK (has (unknown, "audio.outputGuard") && ! has (unknown, "audio.autoWarpDropClipLaunch"));
    // every id listed is a known extra, on by default
    for (const auto& release : defaultsReleases())
        for (const auto id : release.ids)
            CHECK (defaultOn (id) && titleOf (id) != id);
    CHECK (parseSeen ("0.1.35\r\n") == "0.1.35");
    CHECK (parseSeen ("garbage").empty());
}

#include "core/CacheView.h"

TEST (cache190zbb_clear_never_takes_what_a_project_plays)
{
    using namespace lynx::cacheview;
    CHECK (! clearable (Kind::videoSound));
    CHECK (! clearable (Kind::adrTakes));
    CHECK (clearable (Kind::sampleCopies) && clearable (Kind::waveforms) && clearable (Kind::pluginPictures) && clearable (Kind::decodedAudio));
    CHECK (! clearableFile (Kind::videoSound, "clip (audio) 1a2b3c4d.wav"));
    CHECK (clearableFile (Kind::sampleCopies, "0123abcd.L.pcm"));
    CHECK (clearableFile (Kind::sampleCopies, "0123abcd.str"));
    CHECK (! clearableFile (Kind::sampleCopies, "0123abcd.str.77.tmp")); // (a write in progress)
    CHECK (! clearableFile (Kind::sampleCopies, "0123abcd.R.same"));
    CHECK (folderOf (Kind::videoSound) == "video-audio");
    CHECK (folderOf (Kind::sampleCopies).empty());
}

TEST (cache190zbb_budget_keeps_todays_limits_by_default)
{
    using namespace lynx::cacheview;
    CHECK (parseBudgetGb ("") == defaultBudgetGb);
    CHECK (parseBudgetGb ("junk") == defaultBudgetGb);
    CHECK (parseBudgetGb ("10\n") == 10);
    CHECK (parseBudgetGb ("7") == 5);   // (down to a choice)
    CHECK (parseBudgetGb ("0") == defaultBudgetGb);
    CHECK (clampBudgetGb (999) == 50);
    const auto before = budgetGb().load();
    budgetGb() = defaultBudgetGb;
    // the default = the two limits LYNX SHARE had: 2 GB decoded + 1 GB stretched
    CHECK (pcmLimitBytes() == 2048LL * 1024 * 1024);
    CHECK (stretchLimitBytes() == 1024LL * 1024 * 1024);
    budgetGb() = before;
    CHECK (sizeText (0) == "0 MB");
    CHECK (sizeText (1288490188) == "1.2 GB");
    CHECK (sizeText (41943040) == "40 MB");
    CHECK (sizeText (3000) == "3 KB");
}
