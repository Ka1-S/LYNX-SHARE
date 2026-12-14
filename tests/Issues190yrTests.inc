// Round 190yr (0.1.35 GitHub issues): #507 crash attribution, #479 swing reach, #508 export lead-in, #501 the glide's switch

#include <algorithm>
#include "core/CrashReport.h"
#include "core/ExportOptions.h"
#include "core/ExtrasDefaults.h"
#include "core/LynxExtras.h"
#include "core/Song.h"
#include "core/TrackSpacers.h"

// Issue #507: the reporter's Linux crash file (0.1.34): the crash handler's frames, libc's memcpy, then DecentSampler
TEST (issues190yr_507_plugin_of_crash_frames)
{
    using lynx::crashreport::pluginOfCrashFrames;
    const std::string linuxCrash =
        "/tmp/.mount_LYNX-0GOKJaO/usr/bin/LYNX(+0x842199) [0x5679eba71199]\n"
        "/tmp/.mount_LYNX-0GOKJaO/usr/bin/LYNX(+0xe16f78) [0x5679ec045f78]\n"
        "/lib/x86_64-linux-gnu/libc.so.6(+0x42520) [0x7778a0642520]\n"
        "/lib/x86_64-linux-gnu/libc.so.6(+0x1a1089) [0x7778a07a1089]\n"
        "/home/anon/.vst3/DecentSampler.vst3/Contents/x86_64-linux/DecentSampler.so(+0x528dfe) [0x77789d728dfe]\n"
        "/home/anon/.vst3/DecentSampler.vst3/Contents/x86_64-linux/DecentSampler.so(+0x54335e) [0x77789d74335e]\n"
        "/tmp/.mount_LYNX-0GOKJaO/usr/bin/LYNX(+0x25b45d2) [0x5679ed7e35d2]\n"
        "\n--- frames (module+offset)\nsignal 11 (segmentation fault)\n0: LYNX+0xe16f78\n1: libc.so.6+0x42520\n2: libc.so.6+0x1a1089\n"
        "3: DecentSampler.so+0x528dfe\n4: DecentSampler.so+0x54335e\n5: LYNX+0x25b45d2\n";
    CHECK (pluginOfCrashFrames (linuxCrash) == "DecentSampler");
    // Windows: the VST3 binary is the module itself
    CHECK (pluginOfCrashFrames ("--- frames (module+offset)\nEXCEPTION_ACCESS_VIOLATION\n0: LYNX.exe+0x10\n1: ntdll.dll+0x20\n2: Vital.vst3+0x1234\n") == "Vital");
    CHECK (pluginOfCrashFrames ("--- frames\n0: LYNX+0x1\n1: Synth.clap+0x2\n") == "Synth");
    // LYNX's own crash, a GPU driver, the system: no plugin
    CHECK (pluginOfCrashFrames ("--- frames\n0: LYNX+0x1\n1: libc.so.6+0x2\n2: LYNX+0x3\n").empty());
    CHECK (pluginOfCrashFrames ("/usr/lib/libnvidia-glcore.so.580(+0x1) [0x1]\n--- frames\n0: LYNX+0x1\n1: libnvidia-glcore.so.580+0x1\n").empty());
    CHECK (pluginOfCrashFrames ("--- frames\n0: LYNX.exe+0x1\n1: nvoglv64.dll+0x2\n").empty());
    CHECK (pluginOfCrashFrames ("no frames part").empty());
    CHECK (pluginOfCrashFrames ("").empty());
    // only the top frames count (a plugin far down the stack only called LYNX)
    std::string deep = "--- frames\n";
    for (int i = 0; i < 12; ++i)
        deep += std::to_string (i) + ": LYNX+0x" + std::to_string (i) + "\n";
    deep += "12: Late.vst3+0x1\n";
    CHECK (pluginOfCrashFrames (deep).empty());
}

// Issue #479: the reporter's TESTBEAT.lynx has every drum hit on an eighth (0, 480, 960... at 960 PPQ) and the drum
// channels' Swing mix at 0: FL's swing (odd 1/16 steps only) moves nothing there, and the knob now says why
TEST (issues190yr_479_swing_reach)
{
    using namespace lynx;
    Song song;
    song.channels.resize (2);
    song.patterns.resize (1);
    CHECK (swingReach (song, 0) == SwingReach::noNotes);
    CHECK (swingReach (song, 5) == SwingReach::noNotes);
    auto note = [] (std::int64_t start, int channel) { Note n; n.start = start; n.channel = channel; return n; };
    for (int k = 0; k < 16; k += 2) // eighths: steps 0, 2, 4... (FL's 1, 3, 5...)
        song.patterns[0].notes.push_back (note (k * ticksPerStep, 0));
    CHECK (swingReach (song, 0) == SwingReach::noOffbeatSixteenths);
    for (const auto& n : song.patterns[0].notes)
        CHECK (swingDelay (n.start, 1.0f) == 0); // (what swingReach stands for)
    song.patterns[0].notes.push_back (note (3 * ticksPerStep, 1)); // an off-beat sixteenth
    song.channels[1].swingMix = 0.0f;
    CHECK (swingReach (song, 0) == SwingReach::swingMixZero);
    song.channels[1].swingMix = 0.5f;
    CHECK (swingReach (song, 0) == SwingReach::moves);
    CHECK (swingDelay (3 * ticksPerStep, 1.0f, 0.5f) > 0);
    // a muted note moves nothing
    song.patterns[0].notes.edit().back().muted = true;
    CHECK (swingReach (song, 0) == SwingReach::noOffbeatSixteenths);
    // a note exactly between two steps is not moved by swingDelay either
    song.patterns[0].notes.push_back (note (ticksPerStep / 2, 1));
    CHECK (swingDelay (ticksPerStep / 2, 1.0f) == 0);
    CHECK (swingReach (song, 0) == SwingReach::noOffbeatSixteenths);
}

// Integration 190yx (190yr's #479 hint x 190yt's "Swing on 8th notes"): with the eighths' swing on, the reach is asked on
// the grid swingDelay then uses, so the reporter's eighths do move and an off-beat sixteenth alone does not
TEST (int190yx_479_swing_reach_follows_swing_eighths)
{
    using namespace lynx;
    Song song;
    song.channels.resize (1);
    song.patterns.resize (1);
    song.swing = 0.5f;
    auto note = [] (std::int64_t start) { Note n; n.start = start; n.channel = 0; return n; };
    for (int k = 0; k < 16; k += 2) // eighths: steps 0, 2, 4...
        song.patterns[0].notes.push_back (note (k * ticksPerStep));
    CHECK (swingReach (song, 0) == SwingReach::noOffbeatSixteenths);
    song.swingEighths = true;
    CHECK (swingReach (song, 0) == SwingReach::moves);
    CHECK (swingDelay (2 * ticksPerStep, scheduledSwing (song.swing, true)) > 0); // (the off-beat eighth swingReach found)
    song.patterns[0].notes.clear();
    song.patterns[0].notes.push_back (note (4 * ticksPerStep));
    song.patterns[0].notes.push_back (note (3 * ticksPerStep)); // an off-beat sixteenth: on the eighths' grid it sits between two eighths
    CHECK (swingDelay (3 * ticksPerStep, scheduledSwing (song.swing, true)) == 0);
    CHECK (swingReach (song, 0) == SwingReach::noOffbeatSixteenths);
    song.swingEighths = false;
    CHECK (swingReach (song, 0) == SwingReach::moves);
}

// Issue #508: "Silence at start" (REAPER's negative render start): saved only when set, the smpl loop and the markers after it
TEST (issues190yr_508_lead_silence_options)
{
    using namespace lynx::exportopts;
    Options o;
    CHECK (o.leadSeconds == 0.0);
    CHECK (toText (o).find ("leadSilence") == std::string::npos); // (the settings text of everyone who never sets it stays as it was)
    CHECK (leadFrames (o, 48000.0) == 0);
    o.leadSeconds = 2.0;
    CHECK (toText (o).find ("leadSilence=") != std::string::npos);
    CHECK (fromText (toText (o)).leadSeconds == 2.0);
    CHECK (leadFrames (o, 48000.0) == 96000);
    CHECK (leadFrames (o, 44100.0) == 88200);
    o.leadSeconds = 0.5;
    CHECK (leadFrames (o, 44100.0) == 22050);
    o.leadSeconds = -3.0;
    CHECK (clamped (o).leadSeconds == 0.0);
    o.leadSeconds = 1000.0;
    CHECK (clamped (o).leadSeconds == 60.0);

    // the smpl loop: [lead, lead + music − 1]; without a lead: [0, music − 1] as before
    const auto loopOf = [] (const WavExtras& x) {
        const auto b = wavExtraChunks (x, 48000.0, x.leadFrames + x.musicFrames);
        const auto at = std::search (b.begin(), b.end(), std::begin ("smpl"), std::begin ("smpl") + 4);
        if (at == b.end())
            return std::pair<std::uint32_t, std::uint32_t> { 0xffffffffu, 0xffffffffu };
        const auto body = (std::size_t) (at - b.begin()) + 8;
        const auto u32 = [&] (std::size_t i) { return (std::uint32_t) b[i] | ((std::uint32_t) b[i + 1] << 8) | ((std::uint32_t) b[i + 2] << 16) | ((std::uint32_t) b[i + 3] << 24); };
        return std::pair<std::uint32_t, std::uint32_t> { u32 (body + 36 + 8), u32 (body + 36 + 12) };
    };
    WavExtras x;
    x.loop = true;
    x.musicFrames = 1000;
    CHECK (loopOf (x) == (std::pair<std::uint32_t, std::uint32_t> { 0u, 999u }));
    x.leadFrames = 500;
    CHECK (loopOf (x) == (std::pair<std::uint32_t, std::uint32_t> { 500u, 1499u }));
}

// Issue #501: the wheel's zoom / scroll glide has a switch of its own (on by default and in FL-exact: FL glides too)
TEST (issues190yr_501_smooth_view_switch)
{
    using namespace lynx::extras;
    bool known = false;
    for (const auto& item : items)
        known = known || item.id == std::string_view ("appearance.smoothView");
    CHECK (known);
    CHECK (defaultOn ("appearance.smoothView"));
    CHECK (flExactOn ("appearance.smoothView"));
    CHECK (isVisual ("appearance.smoothView"));
    CHECK (! gestureDefault ("appearance.smoothView") && ! soundDefault ("appearance.smoothView"));
}

// Issue #503: visual spacers (REAPER's): above / below the selected tracks, removed around them; a view, so the extra's
// switch only hides them
TEST (issues190yr_503_track_spacers)
{
    using namespace lynx;
    Song s;
    s.playlistTracks.resize (6);
    CHECK (! spacers::any (s));
    spacers::insertBelow (s, { 1, 2 });
    CHECK (spacers::below (s, 2) && ! spacers::below (s, 1) && spacers::gapAfter (s, 2) == spacers::gapHeight);
    spacers::insertAbove (s, { 1, 2 });
    CHECK (spacers::below (s, 0) && spacers::any (s));
    spacers::insertAbove (s, { 0 }); // (none above the first track)
    CHECK (! spacers::below (s, -1));
    CHECK (spacers::anyAround (s, { 1, 2 }) && ! spacers::anyAround (s, { 4 }));
    spacers::removeAround (s, { 1, 2 });
    CHECK (! spacers::any (s));
    spacers::insertBelow (s, { 40 }); // (a row past the stored tracks: the list grows)
    CHECK ((int) s.playlistTracks.size() == 41 && spacers::below (s, 40));
    spacers::enabled = false;
    CHECK (spacers::gapAfter (s, 40) == 0);
    spacers::enabled = true;
    CHECK (extras::defaultOn ("playlist.trackSpacers") && ! extras::flExactOn ("playlist.trackSpacers"));
}
