// Round 190xm (0.1.35's GitHub issues batch), the lead's part: #483 (export wildcards: numbers alone plus unit twins).

#include "core/ExportNaming.h"
#include "core/ExportOptions.h"

TEST (issues190xm_483_wildcards_numbers_and_unit_twins)
{
    using namespace lynx::exportnaming;
    Context c;
    c.project = "Song";
    c.bpm = 80.0;
    c.sampleRate = 48000;
    c.bitDepth = "24bit";
    CHECK (resolve ("$bpm", c) == "80");
    CHECK (resolve ("$bpmunit", c) == "80BPM");
    CHECK (resolve ("$samplerate", c) == "48000");
    CHECK (resolve ("$samplerateunit", c) == "48000Hz");
    CHECK (resolve ("$sampleratekhz", c) == "48");
    CHECK (resolve ("$sampleratekhzunit", c) == "48kHz");
    CHECK (resolve ("$bitdepth", c) == "24");
    CHECK (resolve ("$bitdepthunit", c) == "24bit");
    CHECK (resolve ("$BitDepthUnit", c) == "24bit"); // (case ignored)
    c.sampleRate = 44100;
    CHECK (resolve ("$sampleratekhzunit", c) == "44.1kHz");
    c.bitDepth = "320kbps";
    CHECK (resolve ("$bitdepth", c) == "320");
    CHECK (resolve ("$bitdepthunit", c) == "320kbps");
    c.bpm = 87.5;
    CHECK (resolve ("$bpmunit", c) == "87.5BPM");
    // every twin is offered in the list next to its number (before or after: #392 keeps kHz right after Hz)
    int twins = 0;
    const auto n = std::size (wildcards);
    for (std::size_t i = 0; i < n; ++i)
        if (wildcards[i].token.size() > 4 && wildcards[i].token.substr (wildcards[i].token.size() - 4) == "unit")
        {
            const auto base = wildcards[i].token.substr (0, wildcards[i].token.size() - 4);
            twins += (i > 0 && base == wildcards[i - 1].token) || (i + 1 < n && base == wildcards[i + 1].token);
        }
    CHECK (twins == 4);
}

TEST (issues190xm_483_old_templates_keep_their_names)
{
    using namespace lynx;
    CHECK (exportnaming::migrateBitDepth483 ("$project_$bitdepth") == "$project_$bitdepthunit");
    CHECK (exportnaming::migrateBitDepth483 ("$BITDEPTH-$bitdepthX $$bitdepth") == "$BITDEPTHunit-$bitdepthunitX $$bitdepth");
    CHECK (exportnaming::migrateBitDepth483 ("$bpm $bitdept") == "$bpm $bitdept");
    // export settings / presets saved before 0.1.35 (no "nameTemplateV") are migrated once; new ones are kept as typed
    exportopts::Options o;
    o.nameTemplate = "$project_$bitdepth";
    const auto now = exportopts::toText (o);
    CHECK (now.find ("nameTemplateV=2") != std::string::npos);
    CHECK (exportopts::fromText (now).nameTemplate == "$project_$bitdepth");
    std::string old = now;
    old.erase (old.find ("nameTemplateV=2\n"), std::string ("nameTemplateV=2\n").size());
    CHECK (exportopts::fromText (old).nameTemplate == "$project_$bitdepthunit");
    exportnaming::Context c;
    c.project = "Song";
    c.bitDepth = "24bit";
    CHECK (exportnaming::resolve (exportopts::fromText (old).nameTemplate, c) == "Song_24bit"); // the same name as 0.1.34 gave
}

#include "core/WorkClock.h"
#include "core/LynxExtras.h"
#include "core/ExtrasDefaults.h"

TEST (issues190xm_498_working_time_as_fl_unless_the_extra)
{
    using namespace lynx;
    // FL (REA 167g): the clock runs all the time the project is open, in front or not, idle or not
    CHECK (workclock::counts (false, false, 10000.0, false));
    CHECK (workclock::counts (false, true, 0.0, false));
    // the extra: only in front, and only with input in the last 5 minutes (or while playing / recording)
    CHECK (workclock::counts (true, true, 10.0, false));
    CHECK (! workclock::counts (true, false, 10.0, false));
    CHECK (! workclock::counts (true, false, 10.0, true));
    CHECK (! workclock::counts (true, true, 301.0, false));
    CHECK (workclock::counts (true, true, 301.0, true));
    // off by default (it changes the saved working time against FL's), listed on Settings › LYNX extras
    CHECK (! workclock::activeOnly);
    CHECK (! extras::defaultOn ("files.workTimeActive"));
    bool listed = false;
    for (const auto& item : extras::items)
        listed = listed || item.id == "files.workTimeActive";
    CHECK (listed);
}

#include "core/ClipCues.h"

TEST (issues190xm_376_377_playlist_cues)
{
    using namespace lynx;
    // #376: a channel at -inf dB
    ChannelDef c;
    CHECK (! clipcues::channelSilent (c));
    c.volume = 0.0f;
    CHECK (clipcues::channelSilent (c));
    // #377: a soloed insert no Playlist track shows
    Song s;
    s.mixer.resize (12);
    s.channels.resize (2);
    s.playlistTracks.resize (3);
    CHECK (clipcues::unshownSolos (s).empty());
    s.mixer[10].solo = true;
    CHECK (clipcues::unshownSolos (s) == std::vector<int> { 10 });
    s.playlistTracks[1].mode = PlaylistTrackMode::audio; // a track linked to it: the Playlist shows that solo
    s.playlistTracks[1].mixerTrack = 10;
    CHECK (clipcues::unshownSolos (s).empty());
    s.playlistTracks[1].mode = PlaylistTrackMode::unassigned;
    s.playlistTracks[2].mode = PlaylistTrackMode::instrument; // an instrument track whose channel plays through it
    s.playlistTracks[2].channel = 1;
    s.channels[1].mixerTrack = 10;
    CHECK (clipcues::unshownSolos (s).empty());
    s.channels[1].mixerTrack = 3;
    s.mixer[0].solo = true; // (the Master is never "unshown")
    CHECK (clipcues::unshownSolos (s) == std::vector<int> { 10 });
    // both on by default (visual only), with their switches on the extras page
    CHECK (clipcues::channelVolume && clipcues::insertSolo);
    CHECK (extras::defaultOn ("playlist.channelVolumeCue") && extras::defaultOn ("playlist.insertSoloCue"));
    CHECK (! extras::flExactOn ("playlist.channelVolumeCue") && ! extras::flExactOn ("playlist.insertSoloCue"));
}

TEST (issues190xm_422_area_tones_extra)
{
    using namespace lynx;
    CHECK (extras::defaultOn ("appearance.areaTones") && ! extras::flExactOn ("appearance.areaTones") && extras::isVisual ("appearance.areaTones"));
    bool listed = false;
    for (const auto& item : extras::items)
        listed = listed || item.id == "appearance.areaTones";
    CHECK (listed);
}

#include "core/MacUpdateSwap.h"
#include <algorithm>
#include <filesystem>
#include <fstream>

TEST (issues190xm_441_mac_swap_script_quotes_and_order)
{
    using namespace lynx::macupdate;
    CHECK (shellQuote ("a b") == "'a b'");
    CHECK (shellQuote ("it's") == "'it'\\''s'");
    SwapPlan p;
    p.pid = 42;
    p.target = "/Applications/LYNX.app";
    p.staged = stagedPathFor (p.target);
    p.project = "/Users/me/My 'song'.lynx";
    p.log = "/tmp/x.log";
    const auto s = swapScript (p);
    CHECK (p.staged == "/Applications/LYNX.app.update");
    CHECK (s.find ("pid=42\n") != std::string::npos);
    // waits, then moves the old app away before the new one comes in, then opens it with the project
    CHECK (s.find ("target='/Applications/LYNX.app'\n") != std::string::npos && s.find ("staged='/Applications/LYNX.app.update'\n") != std::string::npos);
    CHECK (s.find ("project='/Users/me/My '\\''song'\\''.lynx'\n") != std::string::npos);
    const auto wait = s.find ("kill -0"), check = s.find ("/usr/bin/codesign --verify --deep --strict \"$staged\""),
               away = s.find ("mv \"$target\" \"$target.old\""), in = s.find ("mv \"$staged\" \"$target\""), open = s.find ("if launch; then");
    CHECK (wait != std::string::npos && check != std::string::npos && away != std::string::npos && in != std::string::npos && open != std::string::npos);
    CHECK (wait < check && check < away && away < in && in < open);
    CHECK (s.find ("/usr/bin/open -n \"$target\" --args \"$project\"") != std::string::npos);
}

#if ! defined(_WIN32)
#include "platform/DetachedProcess.h"
#include <csignal>
#include <cstdlib>
#include <sys/wait.h>

// The script started as LYNX starts it (LYNX opens the log for it), to its end: the exit code
static int runSwapScript (const std::filesystem::path& script, const std::string& log)
{
    int status = -1;
    const auto pid = lynx::platform::startDetached ({ "/bin/sh", script.string() }, log);
    return pid > 0 && ::waitpid (pid, &status, 0) == pid && WIFEXITED (status) ? WEXITSTATUS (status) : -1;
}

TEST (issues190xm_441_mac_swap_script_runs)
{
    namespace fs = std::filesystem;
    using namespace lynx::macupdate;
    const auto dir = fs::temp_directory_path() / "lynx190xm-swap";
    fs::remove_all (dir);
    fs::create_directories (dir / "LYNX.app");
    fs::create_directories (dir / "LYNX.app.update");
    std::ofstream (dir / "LYNX.app" / "v") << "old";
    std::ofstream (dir / "LYNX.app.update" / "v") << "new";
    SwapPlan p;
    p.pid = 4194000; // (no such process: the script goes on at once)
    p.target = (dir / "LYNX.app").string();
    p.staged = stagedPathFor (p.target);
    p.log = (dir / "swap.log").string();
    // (round 193d: the script looks whether LYNX runs, so the stand-in for `open` leaves a file and the list then shows it)
    p.openCommand = "touch " + shellQuote ((dir / "up").string()) + "; echo opened";
    p.listCommand = "( [ ! -f " + shellQuote ((dir / "up").string()) + " ] || echo " + shellQuote ("77 " + p.target + "/Contents/MacOS/LYNX") + " )";
    p.checkCommand = "true";
    p.startSeconds = 1;
    p.staySeconds = 0;
    CHECK (writeSwapScript ((dir / "swap.sh").string(), p));
    CHECK (runSwapScript (dir / "swap.sh", p.log) == 0);
    std::string v, log;
    std::getline (std::ifstream (dir / "LYNX.app" / "v"), v);
    {
        std::ifstream in (dir / "swap.log");
        log.assign (std::istreambuf_iterator<char> (in), {});
    }
    CHECK (v == "new");
    CHECK (! fs::exists (dir / "LYNX.app.update") && ! fs::exists (dir / "LYNX.app.old"));
    CHECK (log.find ("swapped") != std::string::npos && log.find ("opened") != std::string::npos);
    // no staged app: nothing moves
    CHECK (runSwapScript (dir / "swap.sh", p.log) > 0);
    std::getline (std::ifstream (dir / "LYNX.app" / "v"), v);
    CHECK (v == "new");
    fs::remove_all (dir);
}
#endif

// Issue #441 (round 193d): 0.1.35 swapped the bundles and LYNX did not come back. The script with stand-ins for `open` and
// for the list of running programs: every way it can go
#if ! defined(_WIN32)
namespace macswap193d
{
namespace fs = std::filesystem;
struct Run
{
    int code = -1;
    std::string log, result, version, args;
    int opens = 0;
    bool kept = false, staged = false, failed = false; // LYNX.app.old, .update, .failed are there at the end
    bool has (const char* text) const { return log.find (text) != std::string::npos; }
};
inline std::string read (const fs::path& f)
{
    std::ifstream in (f, std::ios::binary);
    return { std::istreambuf_iterator<char> (in), {} };
}
// `open`: the stand-in's script (its last argument words: the bundle, "--args", the project; $dir/ps is the process list,
// $n the number of the call). `program`: what the new bundle's own program does. `list`: "" = the file $dir/ps
inline Run run (const char* name, const std::string& open, const std::string& program = "exit 0", const std::string& list = {},
                const std::string& project = {}, bool installed = true, const std::string& processes = {}, bool staged = true,
                const std::string& check = "exit 0", const std::string& ending = {}, const std::string& groups = {})
{
    using namespace lynx::macupdate;
    const auto dir = fs::temp_directory_path() / ("lynx 193d-swap it's " + std::string (name));
    fs::remove_all (dir);
    const auto q = shellQuote (dir.string());
    SwapPlan p;
    p.pid = 4194000; // (no such process: the script goes on at once)
    p.target = (dir / "LYNX.app").string();
    p.staged = stagedPathFor (p.target);
    fs::create_directories (dir / "LYNX.app.update" / "Contents" / "MacOS");
    if (installed)
    {
        fs::create_directories (dir / "LYNX.app" / "Contents");
        std::ofstream (dir / "LYNX.app" / "v") << "old";
        std::ofstream (dir / "LYNX.app" / "Contents" / "Info.plist")
            << "<key>CFBundleIdentifier</key>\n<string>com.ka1-s.lynx</string>\n<key>CFBundleShortVersionString</key>\n<string>0.1.36</string>\n";
    }
    std::ofstream (dir / "LYNX.app.update" / "v") << "new";
    const auto exe = dir / "LYNX.app.update" / "Contents" / "MacOS" / "LYNX";
    std::ofstream (exe) << "#!/bin/sh\ndir=" << q << "\n" << program << "\n";
    fs::permissions (exe, fs::perms::owner_all);
    if (! staged)
        fs::remove_all (p.staged);
    std::ofstream (dir / "ps") << processes;
    std::ofstream (dir / "groups") << groups;
    std::ofstream (dir / "open.sh") << "dir=" << q << "\necho x >> \"$dir/opens\"\nn=$(($(wc -l < \"$dir/opens\")))\n"
                                    << "for a in \"$@\"; do echo \"$a\"; done > \"$dir/args\"\n" << open << "\n";
    std::ofstream (dir / "list.sh") << "dir=" << q << "\n" << (list.empty() ? "cat \"$dir/ps\"" : list) << "\n";
    p.project = project;
    p.log = (dir / "swap.log").string();
    p.result = (dir / "result.txt").string();
    p.openCommand = "/bin/sh " + shellQuote ((dir / "open.sh").string()) + " -n";
    p.listCommand = "/bin/sh " + shellQuote ((dir / "list.sh").string());
    std::ofstream (dir / "check.sh") << "dir=" << q << "\n" << check << "\n";
    p.checkCommand = "/bin/sh " + shellQuote ((dir / "check.sh").string());
    // (a process's group: $dir/groups, "<pid> <group>" a line; one not named there leads a group of its own: another window)
    std::ofstream (dir / "group.sh") << "dir=" << q << "\ng=$(awk -v p=\"$1\" '$1 == p {print $2}' \"$dir/groups\" 2>/dev/null)\necho \"${g:-$1}\"\n";
    p.groupCommand = "/bin/sh " + shellQuote ((dir / "group.sh").string());
    p.othersSeconds = 0;
    p.version = ending;
    p.startSeconds = 1;
    p.staySeconds = 0;
    p.pauseSeconds = 0;
    CHECK (writeSwapScript ((dir / "swap.sh").string(), p));
    std::ofstream (dir / "result.txt") << swapNotBegun << "\n"; // (as LYNX leaves it before it quits)
    Run r;
    r.code = runSwapScript (dir / "swap.sh", p.log);
    r.log = read (dir / "swap.log");
    r.result = read (dir / "result.txt");
    r.version = read (dir / "LYNX.app" / "v");
    r.args = read (dir / "args");
    const auto opens = read (dir / "opens");
    r.opens = (int) std::count (opens.begin(), opens.end(), '\n');
    r.kept = fs::exists (dir / "LYNX.app.old");
    r.staged = fs::exists (dir / "LYNX.app.update");
    r.failed = fs::exists (dir / "LYNX.app.failed");
    fs::remove_all (dir);
    return r;
}
inline const std::string comesUp = "echo \"  77 $dir/LYNX.app/Contents/MacOS/LYNX --x\" >> \"$dir/ps\"";
} // namespace macswap193d

TEST (issues193d_441_mac_swap_opens_and_looks)
{
    using namespace macswap193d;
    {
        const auto r = run ("ok", comesUp);
        CHECK (r.code == 0 && r.opens == 1 && r.version == "new" && r.result.empty() && ! r.kept && ! r.staged && ! r.failed);
        CHECK (r.has ("swapped") && r.has ("open, try 1: exit code 0") && r.has ("LYNX runs (process 77)"));
        CHECK (r.args.find ("--args") == std::string::npos); // (no project: no arguments at all)
    }
    {
        const auto r = run ("project", comesUp, "exit 0", {}, "/x/My 'song' $HOME `date`  ü.lynx");
        CHECK (r.code == 0 && r.args.find ("LYNX.app\n--args\n/x/My 'song' $HOME `date`  ü.lynx\n") != std::string::npos);
    }
    {
        // `open` refuses twice, then does it
        const auto r = run ("third", "if [ $n -lt 3 ]; then echo 'refused'; exit 5; fi\n" + comesUp);
        CHECK (r.code == 0 && r.opens == 3 && r.result.empty());
        CHECK (r.has ("open, try 1: exit code 5") && r.has ("refused") && r.has ("open, try 3: exit code 0"));
    }
}

TEST (issues193d_441_mac_swap_falls_back)
{
    using namespace macswap193d;
    {
        // `open` says yes and nothing runs: the bundle's own program is started, with the project
        const auto r = run ("direct", "exit 0", comesUp + "\necho \"$1\" > \"$dir/args\"", {}, "/x/a b.lynx");
        CHECK (r.code == 0 && r.opens == 3 && r.result.empty() && r.args == "/x/a b.lynx\n");
        CHECK (r.has ("no new LYNX process after 1 s") && r.has ("starting the program itself") && r.has ("LYNX runs"));
    }
    {
        // nothing helps, not even with the version from before: that one stays, and the next start is told
        const auto r = run ("never", "exit 0");
        CHECK (r.code != 0 && r.version == "old" && ! r.kept && ! r.failed);
        CHECK (lynx::macupdate::parseSwapResult (r.result).kind == lynx::macupdate::SwapResult::Kind::notSwapped);
    }
    {
        // it starts and ends at once: that is no start (the list shows it once after each `open`)
        const auto r = run ("ends", "exit 0", "exit 0",
                            "o=$(cat \"$dir/opens\" 2>/dev/null | wc -l); s=$(cat \"$dir/seen\" 2>/dev/null || echo 0)\n"
                            "if [ $((o)) -gt $((s)) ]; then echo $((o)) > \"$dir/seen\"; echo \"77 $dir/LYNX.app/Contents/MacOS/LYNX\"; fi");
        CHECK (r.code != 0 && r.opens == 6 && r.version == "old" && r.has ("LYNX started (process 77) and ended again"));
    }
    {
        // a second LYNX window of the same bundle was running all along: it is not the new one. Nor is another program
        // that has the bundle's path in its arguments
        const auto dir = std::filesystem::temp_directory_path() / "lynx 193d-swap it's second";
        const auto program = (dir / "LYNX.app" / "Contents" / "MacOS" / "LYNX").string();
        const auto r = run ("second", "echo \"88 /usr/bin/tail $dir/LYNX.app/Contents/MacOS/LYNX\" >> \"$dir/ps\"", "exit 0", {}, {}, true,
                            "55 " + program + "\n");
        // (round 193d, 192d's reading: and nothing is swapped under it)
        CHECK (r.code != 0 && r.opens == 3 && r.version == "old" && ! r.has ("LYNX runs (") && r.has ("LYNX runs from this app in process 55"));
    }
}

// 192d's reading of the script: another LYNX window from the same bundle went on from files that were gone (its plug-in processes
// from the new version's program). Nothing is swapped under it; LYNX's own helpers (its process group) don't count
TEST (issues193d_441_mac_swap_not_under_another_window)
{
    using namespace macswap193d;
    using K = lynx::macupdate::SwapResult::Kind;
    const auto program = [] (const char* name) {
        return (std::filesystem::temp_directory_path() / ("lynx 193d-swap it's " + std::string (name)) / "LYNX.app" / "Contents" / "MacOS" / "LYNX").string();
    };
    {
        const auto r = run ("busy", comesUp, "exit 0", {}, "/x/a b.lynx", true, "55 " + program ("busy") + " /x/other.lynx\n");
        const auto told = lynx::macupdate::parseSwapResult (r.result);
        CHECK (r.version == "old" && r.staged && ! r.kept && r.opens == 1 && r.has ("LYNX runs from this app in process 55"));
        CHECK (told.kind == K::notSwapped && told.detail == "another LYNX window was still open");
        CHECK (r.args.find ("--args\n/x/a b.lynx\n") != std::string::npos); // (the window that quit comes back, with its project)
    }
    {
        // the browser indexer of the LYNX that ended is in its process group: the swap goes on
        const auto r = run ("own helper", comesUp, "exit 0", {}, {}, true, "66 " + program ("own helper") + " --browser-indexer 4194000 x\n",
                            true, "exit 0", {}, "66 4194000\n");
        CHECK (r.code == 0 && r.version == "new" && r.result.empty() && ! r.has ("LYNX runs from this app"));
    }
    {
        // helpers left behind by a session that crashed (a scan child stuck in a plug-in's box, a plugin sandbox, an indexer): in
        // groups of their own now, with no window to close. They must not stop the update (192d's reading)
        const auto exe = program ("leftovers");
        const auto r = run ("leftovers", comesUp, "exit 0", {}, {}, true,
                            "56 " + exe + " --scan-one AudioUnit AudioUnit:Effects/aufx,dely,appl /tmp/r.xml\n"
                            "57 " + exe + " --lynx-plugin-host:lynx_0a1b\n"
                            "58 " + exe + " --browser-indexer 999 /tmp/roots.txt\n"
                            "59 " + exe + " --pluginthumbs /tmp/t\n");
        CHECK (r.code == 0 && r.version == "new" && r.opens == 1 && r.result.empty() && ! r.has ("LYNX runs from this app"));
    }
}

// macOS opens an app with the path decomposed (an "ü" as "u" and two dots), LYNX has it composed: the same program written otherwise
// (here through a link) is LYNX all the same, not "no new LYNX process" and `open` again and again
TEST (issues193d_441_mac_swap_finds_lynx_written_otherwise)
{
    using namespace macswap193d;
    const auto dir = std::filesystem::temp_directory_path() / "lynx 193d-swap it's spelt";
    const auto alias = dir.string() + " alias";
    std::filesystem::remove (alias);
    const auto r = run ("spelt", "ln -sfn \"$dir\" \"$dir alias\"; echo \"77 $dir alias/LYNX.app/Contents/MacOS/LYNX --x\" >> \"$dir/ps\"");
    std::filesystem::remove (alias);
    CHECK (r.code == 0 && r.opens == 1 && r.version == "new" && r.has ("LYNX runs (process 77)") && ! r.has ("no new LYNX process"));
}

// What LYNX asks before "Restart now" quits it: the other windows of its own bundle, one per process group, with their project
TEST (issues193d_441_other_windows_before_restart)
{
    namespace fs = std::filesystem;
    const auto dir = fs::temp_directory_path() / "lynx 193d-others";
    fs::remove_all (dir);
    fs::create_directories (dir / "LYNX.app" / "Contents" / "MacOS");
    fs::create_directories (dir / "Other.app" / "Contents" / "MacOS");
    std::ofstream (dir / "LYNX.app" / "Contents" / "MacOS" / "LYNX") << "x";
    std::ofstream (dir / "Other.app" / "Contents" / "MacOS" / "LYNX") << "x";
    fs::create_directory_symlink (dir, dir.string() + " alias");
    const auto program = (dir / "LYNX.app" / "Contents" / "MacOS" / "LYNX").string();
    const auto alias = dir.string() + " alias/LYNX.app/Contents/MacOS/LYNX";
    const std::string list = "  100   100 " + program + " --browser-indexer 100 x\n" // (own group)
                             "  200   200 " + alias + " /Users/x/My 'song' \xc3\xbc.lynx\n"
                             "  201   200 " + alias + " --browser-indexer 200 y\n"
                             "  300   300 " + (dir / "Other.app" / "Contents" / "MacOS" / "LYNX").string() + "\n" // (another copy of LYNX)
                             "  400   400 /usr/bin/tail " + program + "\n"
                             "  501   500 " + program + " --browser-indexer 500 z\n"
                             "  502   500 " + program + "X\n"
                             // helpers in groups of their own (left behind by a session that crashed): no window to close
                             "  600   600 " + program + " --scan-one VST3 /x.vst3 /tmp/r.xml\n"
                             "  601   601 " + alias + " --lynx-plugin-host:lynx_0a1b\n"
                             "  602   602 " + program + " --browser-indexer 77 /tmp/roots.txt\n";
    const auto found = lynx::macupdate::otherWindows (list, program, 100);
    // (group 500 is only an indexer whose window has gone: a helper left behind, no window)
    CHECK (found.size() == 1 && found[0].pid == 200 && found[0].project == "/Users/x/My 'song' \xc3\xbc.lynx");
    CHECK (lynx::macupdate::otherWindows (list, program, 200).empty()); // (asked from the other one: 100 is its indexer only)
    CHECK (lynx::macupdate::otherWindows ("  700   700 " + program + " --demo\n  800   800 " + program + "\n", program, 100).size() == 2);
    // every helper option HelperDock knows is one; the script's patterns name each, and the sandbox id is the sandbox's own
    for (const auto& h : lynx::helperdock::helperOptions())
    {
        CHECK (lynx::helperdock::forArgs ({ "LYNX", h.option, "x" }, "lynx-plugin-host") == h.policy && h.policy != lynx::helperdock::Policy::regular);
        CHECK (lynx::macupdate::helperPatterns ("lynx-plugin-host").find ("\" " + h.option + "\"") != std::string::npos);
    }
    CHECK (lynx::macupdate::SwapPlan {}.sandboxId == "lynx-plugin-host"); // (= engine/PluginSandbox.h, helperdock190ur checks that one)
    fs::remove (dir.string() + " alias");
    fs::remove_all (dir);
}

TEST (issues193d_441_mac_swap_failure_is_told)
{
    using namespace macswap193d;
    using K = lynx::macupdate::SwapResult::Kind;
    {
        // the new app is gone: LYNX has ended all the same, so the version from before is opened again
        const auto r = run ("gone", comesUp, "exit 0", {}, {}, true, {}, false);
        const auto told = lynx::macupdate::parseSwapResult (r.result);
        CHECK (r.code != 0 && r.opens == 1 && r.version == "old" && r.has ("LYNX runs (process 77)"));
        CHECK (told.kind == K::notSwapped && told.detail == "the new app is missing");
    }
    {
        // the installed app can't be moved (here: it isn't there)
        const auto r = run ("unmovable", "exit 1", "exit 0", {}, {}, false);
        const auto told = lynx::macupdate::parseSwapResult (r.result);
        CHECK (r.code != 0 && told.kind == K::notSwapped && told.detail == "the installed app could not be moved");
    }
    CHECK (lynx::macupdate::parseSwapResult ("").kind == K::none && lynx::macupdate::parseSwapResult ("nonsense here\n").kind == K::none);
    const auto two = lynx::macupdate::parseSwapResult ("not-started LYNX did not start\r\nmore\n");
    CHECK (two.kind == K::notStarted && two.detail == "LYNX did not start");
    const auto none = lynx::macupdate::parseSwapResult (std::string (lynx::macupdate::swapNotBegun) + "\n");
    CHECK (none.kind == K::notSwapped && ! none.detail.empty());
}

// An app that starts has to be left, whatever happens (192d's reading of the script): the old one is there until the new one runs
TEST (issues193d_441_mac_swap_keeps_a_lynx_that_starts)
{
    using namespace macswap193d;
    using K = lynx::macupdate::SwapResult::Kind;
    const std::string onlyOld = "if [ \"$(cat \"$dir/LYNX.app/v\")\" = old ]; then " + comesUp + "; fi";
    {
        // another window is still writing the staged app: it does not go in, the old one is opened with the project, the copy stays that window's
        const auto r = run ("half", comesUp, "exit 0", {}, "/x/a b.lynx", true, {}, true, "echo \"asked about $1\"; exit 1");
        const auto told = lynx::macupdate::parseSwapResult (r.result);
        CHECK (r.version == "old" && r.staged && r.opens == 1 && r.has ("LYNX runs (process 77)") && r.has ("LYNX.app.update"));
        CHECK (told.kind == K::notSwapped && told.detail == "the new app is not complete");
        CHECK (r.args.find ("--args\n/x/a b.lynx\n") != std::string::npos);
    }
    {
        // the new version does not start, asked by `open` or by itself: the old one is back, open, with the project
        const auto r = run ("back", onlyOld, "exit 0", {}, "/x/a b.lynx");
        const auto told = lynx::macupdate::parseSwapResult (r.result);
        CHECK (r.code != 0 && r.version == "old" && r.opens == 4 && ! r.kept && ! r.staged && ! r.failed);
        CHECK (r.has ("swapped") && r.has ("starting the program itself") && r.has ("LYNX runs (process 77)"));
        CHECK (told.kind == K::notSwapped && told.detail == "the new version did not start");
        CHECK (r.args.find ("--args\n/x/a b.lynx\n") != std::string::npos);
    }
    {
        // the old app can't be put back (here: gone): the new one stays where it is, and the next start is told
        const auto r = run ("no way back", "rm -rf \"$dir/LYNX.app.old\"");
        CHECK (r.code != 0 && r.version == "new" && ! r.failed && lynx::macupdate::parseSwapResult (r.result).kind == K::notStarted);
    }
    {
        // two windows had the update ready and the other one has swapped it in: LYNX opens again, and nothing went wrong
        const auto r = run ("second click", comesUp, "exit 0", {}, "/x/a b.lynx", true, {}, false, "exit 0", "0.1.35");
        CHECK (r.opens == 1 && r.result.empty() && r.has ("another LYNX has installed the update") && r.has ("LYNX runs (process 77)"));
        const auto same = run ("gone by hand", comesUp, "exit 0", {}, {}, true, {}, false, "exit 0", "0.1.36");
        CHECK (same.opens == 1 && lynx::macupdate::parseSwapResult (same.result).detail == "the new app is missing");
    }
}

// LYNX in a folder with an umlaut, a real process and the real ps: a Mac app gets no LANG, and ps then writes the path otherwise
TEST (issues193d_441_mac_swap_finds_lynx_in_an_umlaut_folder)
{
    namespace fs = std::filesystem;
    using namespace lynx::macupdate;
    const auto dir = fs::temp_directory_path() / "lynx 193d-swap T\xc3\xb6ne \xe9\x9f\xb3";
    fs::remove_all (dir);
    SwapPlan p;
    p.pid = 4194000;
    p.target = (dir / "LYNX.app").string();
    p.staged = stagedPathFor (p.target);
    fs::create_directories (dir / "LYNX.app" / "Contents" / "MacOS");
    fs::create_directories (dir / "LYNX.app.update" / "Contents" / "MacOS");
   #if defined(__APPLE__)
    const std::string stay = "/bin/sleep", with = "20";
   #else // (Linux: a sleep of many tools in one program doesn't run under another name)
    const std::string stay = "/bin/sh", with = "-c 'for i in 1 2 3 4 5 6 7 8 9; do sleep 1; done'";
   #endif
    fs::copy_file (stay, dir / "LYNX.app.update" / "Contents" / "MacOS" / "LYNX");
    std::ofstream (dir / "open.sh") << "\"$2/Contents/MacOS/LYNX\" " << with << " >/dev/null 2>&1 &\necho $! >> " << shellQuote ((dir / "pids").string()) << "\n";
    p.log = (dir / "swap.log").string();
    p.openCommand = "/bin/sh " + shellQuote ((dir / "open.sh").string()) + " -n";
    p.checkCommand = "true";
    p.startSeconds = 1;
    p.staySeconds = 1;
    p.pauseSeconds = 0;
   #if ! defined(__APPLE__) // (Linux: this locale is there on every machine, macOS's is not)
    if (const auto at = p.listCommand.find ("en_US.UTF-8"); at != std::string::npos)
        p.listCommand.replace (at, 11, "C.UTF-8");
   #endif
    const auto* was = std::getenv ("LC_ALL");
    const std::string before = was != nullptr ? was : "";
    ::setenv ("LC_ALL", "C", 1);
    CHECK (writeSwapScript ((dir / "swap.sh").string(), p));
    const auto code = runSwapScript (dir / "swap.sh", p.log);
    was != nullptr ? ::setenv ("LC_ALL", before.c_str(), 1) : ::unsetenv ("LC_ALL");
    const auto log = macswap193d::read (dir / "swap.log"), pids = macswap193d::read (dir / "pids");
    CHECK (code == 0 && log.find ("open, try 1: exit code 0") != std::string::npos && log.find ("LYNX runs") != std::string::npos);
    CHECK (std::count (pids.begin(), pids.end(), '\n') == 1); // (not opened again and again)
    std::istringstream list (pids);
    for (pid_t pid = 0; list >> pid;)
        ::kill (pid, SIGKILL);
    fs::remove_all (dir);
}

TEST (issues193d_441_a_translocated_app_is_not_swapped)
{
    using lynx::macupdate::isTranslocated;
    CHECK (isTranslocated ("/private/var/folders/td/609dj45d7gl546wl1mn7dsbh0000gn/T/AppTranslocation/099FF34A-57ED-44A4-8EFB-D9936FC8D1A0/d/LYNX.app"));
    CHECK (! isTranslocated ("/Applications/LYNX.app") && ! isTranslocated ("/Users/x/AppTranslocation tests/LYNX.app") && ! isTranslocated (""));
}

TEST (issues193d_441_leftover_is_a_lynx_bundle)
{
    using lynx::macupdate::lynxBundleVersion;
    const std::string head = "<plist version=\"1.0\">\n<dict>\n\t<key>CFBundleExecutable</key>\n\t<string>LYNX</string>\n\t<key>CFBundleIdentifier</key>\n\t<string>",
                      mid = "</string>\n\t<key>CFBundleShortVersionString</key>\n\t<string>", tail = "</string>\n</dict>\n</plist>\n";
    CHECK (lynxBundleVersion (head + "com.ka1-s.lynx" + mid + "0.1.35.1" + tail) == "0.1.35.1");
    CHECK (lynxBundleVersion (head + "com.other.app" + mid + "0.1.35.1" + tail).empty());
    CHECK (lynxBundleVersion ("").empty() && lynxBundleVersion ("bplist00").empty());
    CHECK (lynxBundleVersion ("<key>CFBundleIdentifier</key><true/><string>com.ka1-s.lynx</string>").empty());
    CHECK (lynxBundleVersion ("<key>CFBundleIdentifier</key>").empty());
}

// The swap script has to outlive LYNX, whatever takes LYNX's process group with it (#441). Here by hand: a program leads a group, starts a child that writes a file a little later, ends, and its group is killed.
TEST (issues193d_441_the_swap_script_outlives_lynx)
{
    namespace fs = std::filesystem;
    const auto survives = [] (bool detached) {
        const auto file = fs::temp_directory_path() / ("lynx 193d-detached " + std::to_string (::getpid()) + (detached ? " a" : " b"));
        fs::remove (file);
        const auto line = "sleep 1; echo x > " + lynx::macupdate::shellQuote (file.string());
        int ready[2];
        if (::pipe (ready) != 0)
            return false;
        const auto app = ::fork();
        if (app == 0)
        {
            ::setpgid (0, 0);
            if (detached)
                lynx::platform::startDetached ({ "/bin/sh", "-c", line });
            else if (::fork() == 0) // (as juce::ChildProcess does it)
            {
                ::execl ("/bin/sh", "sh", "-c", line.c_str(), (char*) nullptr);
                ::_exit (127);
            }
            ::usleep (300000);
            [[maybe_unused]] const auto n = ::write (ready[1], "x", 1);
            ::_exit (0);
        }
        char c;
        [[maybe_unused]] const auto n = ::read (ready[0], &c, 1);
        ::kill (-app, SIGKILL);
        int status = 0;
        ::waitpid (app, &status, 0);
        ::close (ready[0]);
        ::close (ready[1]);
        for (int i = 0; i < 40 && ! fs::exists (file); ++i)
            ::usleep (100000);
        const auto there = fs::exists (file);
        fs::remove (file);
        return there;
    };
    CHECK (survives (true));
    CHECK (! survives (false));
}

// LYNX quits only once the script says that it waits (#441: 0.1.35's wrote nothing, and LYNX quit all the same)
TEST (issues193d_441_the_swap_script_says_that_it_waits)
{
    namespace fs = std::filesystem;
    const auto dir = fs::temp_directory_path() / ("lynx 193d-waits it's " + std::to_string (::getpid()));
    fs::create_directories (dir);
    lynx::macupdate::SwapPlan p;
    p.pid = (std::uint32_t) ::getpid(); // (still running: the script goes on waiting)
    p.target = (dir / "LYNX.app").string();
    p.staged = lynx::macupdate::stagedPathFor (p.target);
    p.log = (dir / "swap.log").string();
    const auto before = lynx::macupdate::waitingLine (p.pid) + "\n";
    std::ofstream (dir / "swap.log") << before; // (an older update with the same number)
    CHECK (lynx::macupdate::writeSwapScript ((dir / "swap.sh").string(), p));
    CHECK (lynx::macupdate::scriptWaits (p.log, 0, p.pid) && ! lynx::macupdate::scriptWaits (p.log, (std::int64_t) before.size(), p.pid));
    CHECK (! lynx::macupdate::scriptWaits ((dir / "none.log").string(), 0, p.pid));
    const auto child = lynx::platform::startDetached ({ "/bin/sh", (dir / "swap.sh").string() }, p.log);
    bool waits = false;
    for (int i = 0; i < 100 && child > 0 && ! waits; ++i)
    {
        waits = lynx::macupdate::scriptWaits (p.log, (std::int64_t) before.size(), p.pid);
        ::usleep (50000);
    }
    CHECK (waits);
    if (child > 0)
    {
        ::kill (-child, SIGKILL);
        ::waitpid (child, nullptr, 0);
    }
    CHECK (lynx::platform::startDetached ({ "/no/such program" }) < 0);
    fs::remove_all (dir);
}

// 0.1.35 wrote its script with Windows' line ends (#441), and the shell gave up at the first redirection. The file has none now, and
// LYNX writes it with the function that is tested here, not with juce::File::replaceWithText, which changes line ends
TEST (issues193d_441_the_swap_script_has_unix_line_ends)
{
    namespace fs = std::filesystem;
    const auto dir = fs::temp_directory_path() / ("lynx 193d-ends it's " + std::to_string (::getpid()));
    fs::create_directories (dir);
    lynx::macupdate::SwapPlan p;
    p.pid = 4194000; // (no such process)
    p.target = (dir / "LYNX.app").string();
    p.staged = lynx::macupdate::stagedPathFor (p.target);
    const auto file = (dir / "swap.sh").string();
    CHECK (lynx::macupdate::writeSwapScript (file, p));
    const auto bytes = macswap193d::read (file);
    CHECK (bytes == lynx::macupdate::swapScript (p) && bytes.find ('\r') == std::string::npos && bytes.find ("#!/bin/sh\n") == 0);
    CHECK (! lynx::macupdate::writeSwapScript ((dir / "none" / "swap.sh").string(), p));
    // another window writes its own while the first one's shell still reads this one (it reads on after every command): that stays whole
    std::ifstream reading (file, std::ios::binary);
    p.project = "/another/project of another length.lynx";
    CHECK (lynx::macupdate::writeSwapScript (file, p));
    const std::string still { std::istreambuf_iterator<char> (reading), {} };
    CHECK (still == bytes && macswap193d::read (file) == lynx::macupdate::swapScript (p));
    CHECK (std::distance (fs::directory_iterator (dir), fs::directory_iterator()) == 1); // (nothing else is left)
    // what 0.1.35 wrote: the shell ends with an error, no word of the script's own is in the log
    std::string windows = "exec >>" + lynx::macupdate::shellQuote ((dir / "old.log").string()) + " 2>&1\r\ntrap '' HUP\r\necho never\r\n";
    std::ofstream (dir / "old.sh", std::ios::binary) << windows;
    CHECK (runSwapScript (dir / "old.sh", (dir / "shell.log").string()) > 0);
    CHECK (macswap193d::read (dir / "old.log").find ("never") == std::string::npos && ! macswap193d::read (dir / "shell.log").empty());
    const auto source = macswap193d::read ("src/ui/MacUpdateInstall.cpp");
    CHECK (source.find ("writeSwapScript (") != std::string::npos && source.find ("swapScript (plan)") == std::string::npos);
    fs::remove_all (dir);
}

// The script redirected itself to the log; its shell ended with 1 and its reason was lost (#441). Now the log is open before the
// shell starts: the script has no such line, whatever the shell complains about is in the log, and without a log nothing starts
TEST (issues193d_441_lynx_opens_the_log_of_the_swap_script)
{
    namespace fs = std::filesystem;
    const auto dir = fs::temp_directory_path() / ("lynx 193d-log it's " + std::to_string (::getpid()));
    fs::create_directories (dir);
    lynx::macupdate::SwapPlan p;
    p.pid = 42;
    p.target = "/Applications/LYNX.app";
    p.log = (dir / "swap.log").string();
    const auto script = lynx::macupdate::swapScript (p);
    CHECK (script.find ("exec") == std::string::npos && script.find (p.log) == std::string::npos && script.find ("swap.log") == std::string::npos);
    std::ofstream (dir / "swap.log") << "older\n";
    std::ofstream (dir / "bad.sh") << "echo said\nexec 2>'/no/such folder/x'\necho never\n"; // (a redirection that fails ends the shell)
    CHECK (runSwapScript (dir / "bad.sh", p.log) > 0);
    const auto log = macswap193d::read (dir / "swap.log");
    CHECK (log.find ("older\nsaid\n") == 0 && log.find ("/no/such folder/x") != std::string::npos && log.find ("never") == std::string::npos);
    CHECK (lynx::platform::startDetached ({ "/bin/sh", "-c", "echo x > " + lynx::macupdate::shellQuote ((dir / "ran").string()) }, (dir / "none" / "swap.log").string()) < 0);
    ::usleep (200000);
    CHECK (! fs::exists (dir / "ran"));
    fs::remove_all (dir);
}
#endif
