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
    CHECK (s.find ("kill -0 42") != std::string::npos);
    // waits, then moves the old app away before the new one comes in, then opens it with the project
    const auto wait = s.find ("kill -0"), away = s.find ("mv '/Applications/LYNX.app' '/Applications/LYNX.app.old'"),
               in = s.find ("mv '/Applications/LYNX.app.update' '/Applications/LYNX.app'"), open = s.find ("/usr/bin/open -n '/Applications/LYNX.app' --args '/Users/me/My '\\''song'\\''.lynx'");
    CHECK (wait != std::string::npos && away != std::string::npos && in != std::string::npos && open != std::string::npos);
    CHECK (wait < away && away < in && in < open);
}

#if ! defined(_WIN32)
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
    p.openCommand = "echo opened";
    std::ofstream (dir / "swap.sh") << swapScript (p);
    CHECK (std::system (("/bin/sh " + shellQuote ((dir / "swap.sh").string())).c_str()) == 0);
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
    CHECK (std::system (("/bin/sh " + shellQuote ((dir / "swap.sh").string())).c_str()) != 0);
    std::getline (std::ifstream (dir / "LYNX.app" / "v"), v);
    CHECK (v == "new");
    fs::remove_all (dir);
}
#endif
