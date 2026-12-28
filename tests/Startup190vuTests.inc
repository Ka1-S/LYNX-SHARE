// Round 190vu (issue #433, yannikthegenius, LYNX 0.1.33 Linux AppImage): after a start with the start page off, LYNX no
// longer opened (killed before its window). core/StartupGuard.h: a session that ended before its start finished makes the
// next start a safe start (no start-up project, start page, saved window place / layout, LV2 folder load or start-up
// scan; a notice). The app parts run in --selftest "round190vu" (src/Round190vuCheck.inc); here the rules and, in the
// source, the places that honour the safe start.

#include <filesystem>
#include <fstream>
#include <sstream>

#include "core/StartupGuard.h"

namespace startup190vu
{
inline std::string sourceText (const char* relative)
{
    const auto here = std::filesystem::path (__FILE__).parent_path().parent_path() / "src";
    for (const auto& root : { here, std::filesystem::current_path() / "src", std::filesystem::current_path().parent_path() / "src" })
        if (std::filesystem::is_regular_file (root / relative))
        {
            std::ifstream in (root / relative, std::ios::binary);
            std::stringstream s;
            s << in.rdbuf();
            return s.str();
        }
    return {};
}
} // namespace startup190vu

TEST (startup190vu_unfinished_start_makes_a_safe_start)
{
    using namespace lynx::startupguard;
    const std::string header = "LYNX session\nversion=0.1.34\npid=7\nstart=1\nstarted=2026-12-05T21:04\n" + std::string (headerLine) + "\n";
    // killed after the LV2 lines, before the window (issue #433): only the hang watch's lines, or none
    CHECK (decide (false, header, {}) == Why::unfinishedStart);
    CHECK (decide (false, header, { "UI not responding for 2 s", "UI responding again" }) == Why::unfinishedStart);
    // a safe start that did not finish either: a clean start (issue #433: only a fresh profile helped)
    CHECK (decide (false, header, { std::string (safeStartStep) }) == Why::unfinishedSafe);
    CHECK (decide (false, header, { std::string (safeStartStep), "crashed: backtrace in autosave/crash 2026-12-05 22-00-34.txt" }) == Why::unfinishedSafe);
    CHECK (decide (false, header, { std::string (safeStartStep), std::string (finishedStep) }) == Why::none);
    // (#433's own sessions: crashed in the first second, before the audio device)
    CHECK (decide (false, header, { "crashed: backtrace in autosave/crash 2026-12-05 22-00-34.txt" }) == Why::unfinishedStart);
    // through its start, then a crash: the next start is a normal one
    CHECK (decide (false, header, { std::string (finishedStep), "crashed: backtrace in autosave" }) == Why::none);
    // an older LYNX's session file has no startupSteps line: it cannot tell (0.1.33's sessions never cause a safe start)
    CHECK (decide (false, "LYNX session\nversion=0.1.33\npid=7\n", {}) == Why::none);
    CHECK (! endedBeforeStartFinished ("LYNX session\nstartupSteps=10\n", {})); // (the exact line only)
    CHECK (endedBeforeStartFinished ("LYNX session\r\nstartupSteps=1 \r\n", {}));
    // no unclean session: normal; --safe-mode: always
    CHECK (decide (false, {}, {}) == Why::none);
    CHECK (decide (true, {}, {}) == Why::asked);
    CHECK (decide (true, header, { std::string (finishedStep) }) == Why::asked);
}

// Round 192a (issue #572): the session file keeps the last 60 steps only, so after an hour of work "start-up finished" was no longer
// among them, and LYNX ended by force then made the next start a safe start. A line of its own says it now
TEST (startup192a_a_long_session_that_ends_badly_is_no_unfinished_start)
{
    using namespace lynx::startupguard;
    const std::string header = "LYNX session\nversion=0.1.36\npid=7\nstart=1\nstarted=2026-12-27T21:04\n" + std::string (headerLine) + "\n";
    const auto knows = header + std::string (lineHeader) + "\n"; // (a LYNX that writes the line below)
    std::vector<std::string> hour;
    for (int i = 0; i < 60; ++i)
        hour.push_back (i % 2 == 0 ? "opening the editor of X" : "closing the editor of X");
    CHECK (decide (false, knows + "info.startMode=normal\ninfo.startFinished=1\n", hour) == Why::none);
    CHECK (endedAfterStartFinished (knows + "info.startMode=normal\ninfo.startFinished=1\n", hour));
    CHECK (decide (false, knows + "info.startFinished=1\r\n", { "crashed: backtrace" }) == Why::none);
    // a start with that many steps that never got through: still a safe start, and a clean one after that
    CHECK (decide (false, knows + "info.startMode=normal\n", hour) == Why::unfinishedStart);
    CHECK (! endedAfterStartFinished (knows + "info.startMode=normal\n", hour));
    CHECK (decide (false, knows + "info.startMode=safe\n", hour) == Why::unfinishedSafe);
    CHECK (decide (false, knows + "info.startMode=safe\ninfo.startFinished=1\n", hour) == Why::none);
    // 0.1.34 to 0.1.35.1 wrote no such line, and with its 60 steps full the file cannot tell: a start with 30 plug-ins fills it too (0.1.35.1 wrote 66
    // steps before "start-up finished" with 30, 106 with 50). Judged as those versions did, so a crash in such a start is still followed by a safe one
    CHECK (decide (false, header + "info.startMode=normal\n", hour) == Why::unfinishedStart);
    CHECK (! endedAfterStartFinished (header + "info.startMode=normal\n", hour));
    hour.pop_back();
    CHECK (decide (false, header + "info.startMode=normal\n", hour) == Why::unfinishedStart);
    // (a step's text is no such line)
    CHECK (decide (false, header + "step=10:00:00 info.startFinished=1\n", { "info.startFinished=1" }) == Why::unfinishedStart);
}

TEST (startup190vu_clean_start_keeps_language_setup_and_folders)
{
    using namespace lynx::startupguard;
    for (const auto* kept : { "language.txt", "setup-done.txt", "onboarding.txt", "crash-history.log", "session-running-42.txt" })
        CHECK (keptByCleanStart (kept, false));
    for (const auto* moved : { "ui-options.txt", "workspace.txt", "main-window.txt", "plugins.xml", "new-project.txt", "recentes.txt", "keys.json" })
        CHECK (! keptByCleanStart (moved, false));
    for (const auto* folder : { "sessions", "autosave", "Presets", "JSFX pack", "Settings before the clean start 2026-12-06 09-00-00" })
        CHECK (keptByCleanStart (folder, true));
    CHECK (! keptByCleanStart ("Windows", true));
    CHECK (cleanStartFolder ("2026-12-06 09-00-00") == "Settings before the clean start 2026-12-06 09-00-00");
}

TEST (startup190vu_set_aside_names)
{
    using namespace lynx::startupguard;
    CHECK (setAsideName ("workspace.txt") == "workspace (before safe start).txt");
    CHECK (setAsideName ("main-window.txt") == "main-window (before safe start).txt");
    CHECK (setAsideName ("noext") == "noext (before safe start)");
    const auto files = setAsideFiles();
    CHECK (files.size() == 2);
    CHECK (std::find (files.begin(), files.end(), "ui-options.txt") == files.end()); // (the settings themselves stay)
}

// Issue #433's cause (source checks): the pinned actions' states are never asked while MainComponent's constructor runs
// (a pin of the File menu built the File menu, whose Online session items used the live session manager before it was
// made: SIGSEGV at every start of 0.1.33), and the File menu leaves its live items out while there is no manager. The
// real start on his settings runs in --selftest "round190vu" (src/Round190vuCheck.inc, src/Issue433UiOptions.inc).
TEST (startup190vu_433_pins_wait_for_the_constructor)
{
    const auto pins = startup190vu::sourceText ("ui/Customise190ss.inc");
    const auto component = startup190vu::sourceText ("ui/MainComponent.cpp");
    CHECK (! pins.empty() && ! component.empty());
    const auto at = pins.find ("void MainComponent::refreshPinStates()");
    CHECK (at != std::string::npos);
    CHECK (pins.find ("if (! menusReady || toolbarLayout.pins.empty() || ! toolbarextras::pinnedActions)", at) != std::string::npos);
    const auto ready = component.find ("    menusReady = true;\n");
    CHECK (ready != std::string::npos && component.find ("refreshPinStates();", ready) < component.find ("MainComponent::~MainComponent()"));
    CHECK (component.find ("if (live != nullptr) // (issue #433") != std::string::npos);
}

// The places that read the last session or the plugins at start honour the safe start (source checks)
TEST (startup190vu_safe_start_is_honoured_at_start)
{
    const auto main = startup190vu::sourceText ("Main.cpp");
    const auto host = startup190vu::sourceText ("engine/PluginHost.cpp");
    const auto component = startup190vu::sourceText ("ui/MainComponent.cpp");
    CHECK (! main.empty() && ! host.empty() && ! component.empty());
    // the decision before the engine and the window; the session header and the finished step
    const auto decideAt = main.find ("beginSafeStartIfNeeded (args.contains (\"--safe-mode\"));");
    const auto engineAt = main.find ("void startEngine()");
    CHECK (decideAt != std::string::npos && engineAt != std::string::npos);
    CHECK (main.find ("lynx::startupguard::headerLine.data()") != std::string::npos);
    CHECK (main.find ("noteStartFinished();") != std::string::npos);
    CHECK (main.find ("cleanStartFolder = moveForCleanStart (lynx::PluginHost::settingsFolder()") != std::string::npos);
    // the start page, the maximized window, a given project's plugins
    CHECK (main.find ("openTimeReport != juce::File() || lynx::platform::testMode())\n            && ! lynx::startupguard::active())") != std::string::npos);
    CHECK (main.find ("&& ! lynx::startupguard::active();") != std::string::npos);
    CHECK (main.find ("(lynx::startupguard::active() && fileToOpen.hasFileExtension (\"lynx\"))") != std::string::npos);
    // the in-process LV2 folder load and the start-up scan
    CHECK (host.find ("if (persistent && ! startupguard::active())") != std::string::npos);
    CHECK (component.find ("backgroundScanAtStart()) && startupguard::active())") != std::string::npos);
    // the start-up project: none in a safe start; a last project gone and a damaged template are said
    CHECK (component.find ("startupOutcome = \"safe start: the default project\";") != std::string::npos);
    CHECK (component.find ("startupOutcome = \"last project gone\";") != std::string::npos);
    CHECK (component.find ("startupOutcome = unreadable ? \"template unreadable\" : \"template missing\";") != std::string::npos);
}

// Round 190yi (notes C19 / 190we S9): the start mode of a session goes with its crash / freeze report ("app".startMode),
// so a count of #433-like starts exists; an older LYNX's report has none (the server takes both)
TEST (startup190yi_start_mode_in_reports)
{
    using namespace lynx::startupguard;
    CHECK (std::string (startModeName (Why::none)) == "normal");
    CHECK (std::string (startModeName (Why::asked)) == "asked");
    CHECK (std::string (startModeName (Why::unfinishedStart)) == "safe");
    CHECK (std::string (startModeName (Why::unfinishedSafe)) == "clean");
    lynx::crashreport::ReportInput in;
    in.id = "0f8b6a52-1c2d-4e3f-9a0b-1234567890ab";
    in.kind = "crash";
    in.version = "0.1.35";
    const auto without = lynx::crashreport::buildJson (in, {});
    CHECK (without.find ("startMode") == std::string::npos);
    in.startMode = startModeName (Why::unfinishedStart);
    const auto with = lynx::crashreport::buildJson (in, {});
    CHECK (with.find ("\"language\": \"\", \"startMode\": \"safe\"},") != std::string::npos);
    // written once the session has begun (after the safe-start decision), read back by the reporter
    const auto main = startup190vu::sourceText ("Main.cpp");
    const auto at = main.find ("setSessionInfo (\"startMode\", lynx::startupguard::startModeName (safeStartWhy));");
    CHECK (at != std::string::npos && at > main.find ("beginSafeStartIfNeeded (args.contains (\"--safe-mode\"));"));
    CHECK (startup190vu::sourceText ("ui/CrashReporter.cpp").find ("in.startMode = utf8 (session.info[\"startMode\"]);") != std::string::npos);
    const auto server = startup190vu::sourceText ("../website/api/crash.php");
    CHECK (server.find ("['normal', 'asked', 'safe', 'clean']") != std::string::npos);
}
