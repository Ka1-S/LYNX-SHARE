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
    // every twin is offered in the list, right after its number
    int twins = 0;
    for (std::size_t i = 1; i < std::size (wildcards); ++i)
        if (wildcards[i].token.size() > 4 && wildcards[i].token.substr (wildcards[i].token.size() - 4) == "unit")
            twins += wildcards[i].token.substr (0, wildcards[i].token.size() - 4) == wildcards[i - 1].token;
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
