// Round 191k-B (0.1.35 follow-up): 191h D3 (FL's fast plugin scan in the Browser) and D4 (File › Project files...).

#include "core/PluginScanPolicy.h"
#include "core/ProjectFiles.h"

// FL 2026's fast scan (strings of FLEngine_x64.dll and its Plugin database .nfo files, io2035_191h): a CLAP is
// "[verified from meta data]" (scanflags 1, vendor and id), a VST2 is listed by its file only (scanflags 0) under both
// Installed Effects and Installed Generators. LYNX: CLAP and VST3 with moduleinfo described, the rest not verified,
// each kind named from the file for the Browser's row.
TEST (follow191kb_fast_scan_describes_clap_and_vst3_lists_vst2_by_file)
{
    using namespace lynx::scanpolicy;
    CHECK (fastScanKind ("CLAP", false) == FastScanKind::describe);
    CHECK (fastScanKind ("CLAP", true) == FastScanKind::describe);
    CHECK (fastScanKind ("VST3", true) == FastScanKind::describe);
    CHECK (fastScanKind ("VST", false) == FastScanKind::unverified);
    CHECK (formatOfFile ("C:\\VstPlugins\\LYNX Test Fast2 191h.dll") == "VST");
    CHECK (formatOfFile ("/usr/lib/vst/Thing.so") == "VST");
    CHECK (formatOfFile ("C:\\Program Files\\Common Files\\CLAP\\Surge XT.clap") == "CLAP");
    CHECK (formatOfFile ("C:\\Program Files\\Common Files\\VST3\\Foo.vst3\\") == "VST3");
    // plugins-new.txt (the Browser's Installed › New) is the same list format as plugins-unverified.txt
    const std::vector<std::string> found { "C:\\b.clap", "C:\\a.dll" };
    CHECK (parseUnverified (unverifiedText (found)) == (std::vector<std::string> { "C:\\a.dll", "C:\\b.clap" }));
}

// File › Project files...: every sample the project uses once, with its users, the ones not on disk marked missing,
// then this project's recordings that nothing uses (FL's "Delete unused files and save project" set).
TEST (follow191kb_project_files_lists_used_missing_and_unused_recordings)
{
    lynx::Song song;
    lynx::ChannelDef kick;
    kick.name = "Kick";
    kick.instrument = lynx::InstrumentKind::sampler;
    kick.samplePath = "/proj/Samples/kick.wav";
    song.channels.push_back (kick);
    lynx::ChannelDef snare;
    snare.name = "Snare";
    snare.instrument = lynx::InstrumentKind::sampler;
    snare.samplePath = "/old/drive/snare.wav";
    song.channels.push_back (snare);
    lynx::ChannelDef kick2;
    kick2.name = "Kick 2";
    kick2.instrument = lynx::InstrumentKind::sampler;
    kick2.samplePath = "/proj/Samples/kick.wav"; // (one file, two users: listed once)
    song.channels.push_back (kick2);

    const std::vector<std::string> recordings { "/proj/Audio/Recorded/take_1.wav", "/proj/Samples/kick.wav", "/proj/Audio/Recorded/take_2.wav",
                                                "/proj/Audio/Recorded/take_1.wav" };
    const auto exists = [] (const std::string& path) { return path.rfind ("/proj/", 0) == 0; };
    const auto entries = lynx::projectfiles::list (song, recordings, exists);
    CHECK (entries.size() == 4);
    if (entries.size() != 4)
        return;
    CHECK (entries[0].path == "/proj/Samples/kick.wav" && ! entries[0].missing && ! entries[0].unusedRecording);
    CHECK (entries[0].usedBy == (std::vector<std::string> { "Kick", "Kick 2" }));
    CHECK (entries[1].path == "/old/drive/snare.wav" && entries[1].missing && entries[1].usedBy == (std::vector<std::string> { "Snare" }));
    // the recordings nothing uses, once each, in recording order (kick.wav is used: not listed again)
    CHECK (entries[2].path == "/proj/Audio/Recorded/take_1.wav" && entries[2].unusedRecording && entries[2].usedBy.empty());
    CHECK (entries[3].path == "/proj/Audio/Recorded/take_2.wav" && entries[3].unusedRecording);
    const auto c = lynx::projectfiles::count (entries);
    CHECK (c.used == 2 && c.missing == 1 && c.unusedRecordings == 2);

    // an empty project lists nothing
    CHECK (lynx::projectfiles::list (lynx::Song {}, {}, exists).empty());
}

#include "core/ExtrasDefaults.h"
#include "core/StepPreview.h"

// Issue #536: a step turned on in the step sequencer plays its channel once (LYNX extra, on by default; FL's step clicks are
// silent, REA_rodada165a / 165z-b): only a step the click turns on, never while the song plays; FL-exact turns it off.
TEST (follow191kb_step_click_preview_is_an_extra_on_by_default)
{
    using namespace lynx;
    bool listed = false;
    for (const auto& item : extras::items)
        if (item.id == "rack.stepPreview")
            listed = item.section == "Channel Rack" && extras::uiKeyOf (item) == "rackStepPreview";
    CHECK (listed);
    CHECK (extras::defaultOn ("rack.stepPreview"));
    CHECK (! extras::flExactOn ("rack.stepPreview"));
    CHECK (extras::gestureDefault ("rack.stepPreview")); // (its line says it changes what a click does)
    CHECK (! extras::soundDefault ("rack.stepPreview")); // (the song itself sounds the same)
    CHECK (steppreview::enabled()); // a new profile

    using steppreview::shouldPreview;
    CHECK (shouldPreview (true, true, false, false));   // a step turned on, the song stopped: the channel plays
    CHECK (! shouldPreview (true, false, true, false)); // turned off: silent
    CHECK (! shouldPreview (true, true, true, false));  // already on (a drag over it): silent
    CHECK (! shouldPreview (true, true, false, true));  // the song playing: silent, the step is heard in time
    CHECK (! shouldPreview (false, true, false, false)); // the switch off: FL's silent steps

    // an older ui-options.txt without the key keeps the default (on); a user who switched it off keeps it off
    std::vector<std::string> lines { "rackStepPreview=0", "extrasUserSet=rack.stepPreview" };
    extras::followDefaults (lines);
    CHECK (lines[0] == "rackStepPreview=0");
    std::vector<std::string> notSet { "rackStepPreview=0", "extrasUserSet=" };
    extras::followDefaults (notSet);
    CHECK (notSet[0] == "rackStepPreview=1");
    extras::userSet().clear();
}
