#pragma once

// Round 191u (0.1.35; study /mnt/e/lynx-work/ux036_191r/PROPOSAL.md § b): one list of what LYNX SHARE can do that FL Studio
// can't, and of what is new in each version. It drives the "What's new" notice and card (b3), the Tools guide's "LYNX's
// own" group, Help › What LYNX can do..., the start page's "Did you know" strip, the command palette's feature rows and
// the "Did you know" tips (rounds 2 and 3 of 191u).
//
// Every entry says what the feature is in one short line, the layouts it fits, the version it came in (`since`; "" =
// before 0.1.35, when versions were not yet listed here), what "Try it" does and how much it is worth to someone coming
// from FL Studio or Live (`value` 1-3). The texts must stay true: each names a feature that exists, and its Try it opens
// the place where it is.
//
// "Try it" (`tryIt`) reuses the Tools guide's openers (core/ToolsGuide.h) and adds a few of its own:
//   action:<key-map id>   runs that action (core/KeyMap.h)
//   panel:<id>            shows a main window (playlist, channelRack, pianoRoll, mixer, browser, clipGrid)
//   window:<key>          a tool window the Tools guide opens (customize, plugin-manager, referenceMatch...)
//   guide:<row id>        the Tools guide's Show me on that row
//   settings:<page>       a Settings page (general, extras, audio...)
//   barMenu:<English>     opens that menu of the menu bar ("File", "View", "Help")
//   palette:<text>        the command palette with the text typed
//   addPlugin:<name>      adds that built-in instrument as the layout adds one; addEffect:<name> puts an effect on the
//                         selected mixer track
//   workLike              the "Work like..." choices
//   web:<site path>       a page of lynx-share.com in the app's language
//   ""                    no button (the line says where it is)
//
// No JUCE: tests/Discover191uTests.inc.

#include "core/TrackerShown.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#ifndef TR_NOOP
#define TR_NOOP(text) text
#endif

namespace lynx::featuremap
{
// the layouts an entry fits (as core/ToolsGuide.h's)
enum Layouts : unsigned { pattern = 1u, clipLaunch = 2u, simple = 4u, every = 7u };

struct Feature
{
    const char* id;      // stable ("helix")
    const char* title;   // English, for tr(): a few words
    const char* line;    // English: one short sentence
    unsigned layouts;
    const char* since;   // "0.1.35" = new in that version; "" = before
    const char* tryIt;   // see above
    int value;           // 1-3 (3 = most valuable to a newcomer from FL Studio or Live)
    bool own;            // LYNX's own (shown in "What LYNX can do"); false = a "what's new" entry only (FL parity...)
    const char* keywords = ""; // English words the search finds it by, never shown
};

inline const std::vector<Feature>& features()
{
    static const std::vector<Feature> list {
        // ---- LYNX's own (round 191r's first list; the order is the "What LYNX can do" order)
        { "layouts", TR_NOOP ("Three ways to work"),
          TR_NOOP ("FL Studio's patterns, Live's clip grid or a simple one-window mode, on the same project."), every, "", "workLike", 3, true,
          "layout workflow session view arrangement ableton bandlab clip launch simple" },
        { "palette", TR_NOOP ("Command palette"), TR_NOOP ("Press ? and type: find and run any command, setting or instrument."), every, "",
          "palette:helix", 3, true, "search find command actions" },
        { "formats", TR_NOOP ("Projects from other apps"),
          TR_NOOP ("Open and save FL Studio, Ableton Live, FL Studio Mobile and DAWproject files."), every, "", "barMenu:File", 3, true,
          "flp als flm dawproject export import ableton" },
        { "standIns", TR_NOOP ("Plugin stand-ins"),
          TR_NOOP ("A project that used a plugin you don't have gets a built-in one instead, with its settings."), every, "",
          "web:wiki/plugins/#when-a-plugin-is-not-installed", 3, true, "missing plugin substitute replacement inspired" },
        { "helix", TR_NOOP ("Helix wavetable synth"), TR_NOOP ("LYNX's own wavetable synth, with granular and spectral sources, a modulation matrix and effects."), every, "",
          "addPlugin:Helix", 3, true, "wavetable synth serum vital" },
        { "lynxTune", TR_NOOP ("LYNX Tune"), TR_NOOP ("Pitch correction for voices: key, scale, retune speed and formants."), every, "",
          "addEffect:LYNX Tune", 3, true, "autotune auto-tune pitch correction melodyne vocal" },
        { "ownEffects", TR_NOOP ("Pro effects included"),
          TR_NOOP ("Facet EQ, Apex Limiter, Crest Compressor, Echoform, Epoch Verb and more come built in."), every, "", "addEffect:Facet EQ", 3, true,
          "eq limiter compressor delay reverb pro-q fabfilter" },
        { "polyEdit", TR_NOOP ("Edit notes inside audio"),
          TR_NOOP ("Move or retune one note of a chord in a recording: right-click an audio clip, Edit notes (polyphonic)."),
          pattern | clipLaunch, "", "panel:playlist", 3, true, "melodyne polyphonic pitch note audio" },
        { "stems", TR_NOOP ("Stems and Convert to MIDI"),
          TR_NOOP ("Split a song into drums, bass, instruments and vocals, or turn audio into notes."), pattern | clipLaunch, "",
          "guide:tool.extractStems", 3, true, "stems split vocals remix audio to midi" },
        { "online", TR_NOOP ("Online sessions"), TR_NOOP ("Make music with up to four people over the internet, end-to-end encrypted."),
          every, "", "barMenu:File", 3, true, "collaborate together internet live session" },
        { "detached", TR_NOOP ("Plugin windows anywhere"),
          TR_NOOP ("Pop a plugin window out of LYNX to move it anywhere, even to another screen."), every, "", "settings:general", 3, true,
          "float detach pop out plugin window" },
        { "modulators", TR_NOOP ("Modulators"), TR_NOOP ("LFOs and envelopes that move any knob: right-click a knob, Modulate with."),
          every, "", "window:modulators", 2, true, "lfo envelope modulation" },
        { "chordLane", TR_NOOP ("Chord lane"), TR_NOOP ("The song's chords in a lane over the Playlist, added by hand or detected from audio."),
          pattern | clipLaunch, "", "guide:tool.chordLane", 2, true, "chords harmony" },
        { "chordHelper", TR_NOOP ("Chord helper"), TR_NOOP ("Select a chord in the Piano roll and get ideas for the next one."), pattern, "",
          "guide:tool.chordHelper", 2, true, "chords next chord suggestions" },
        { "sectionsLane", TR_NOOP ("Sections lane"),
          TR_NOOP ("Name the song's parts (verse, chorus...) in a lane over the Playlist."), pattern | clipLaunch, "",
          "panel:playlist", 2, true, "arrangement sections verse chorus" },
        { "trackVersions", TR_NOOP ("Track versions"),
          TR_NOOP ("Keep several takes or ideas on one Playlist track and switch between them: right-click its header."),
          pattern | clipLaunch, "", "panel:playlist", 2, true, "comping takes playlists alternatives" },
        { "smartTempo", TR_NOOP ("Tempo follows a recording"),
          TR_NOOP ("Make the project's tempo follow a take played without a click: right-click the audio clip."), pattern | clipLaunch, "",
          "panel:playlist", 2, true, "smart tempo tempo map free recording" },
        { "analyse", TR_NOOP ("Analyze sample"),
          TR_NOOP ("Find a loop's tempo and key, fit it to the project, or get audio from a link."), every, "", "action:tools.analyseSample", 2,
          true, "bpm key detect download link" },
        { "convertAudio", TR_NOOP ("Convert audio files"),
          TR_NOOP ("Turn many files or a whole folder into one format at once: drop them on the window."), every, "", "action:tools.convertAudio", 2,
          true, "batch converter wav mp3 flac ogg resample" },
        { "similar", TR_NOOP ("Similar samples"), TR_NOOP ("Right-click a sample in the Browser to find others that sound like it."),
          pattern | clipLaunch, "", "panel:browser", 2, true, "find similar sounds" },
        { "tracker", TR_NOOP ("Tracker"), TR_NOOP ("Type a pattern's notes row by row, as in a tracker."), pattern, "", "action:view.tracker", 2, true,
          "tracker renoise rows" },
        { "newWindow", TR_NOOP ("Projects side by side"), TR_NOOP ("Open another project in a window of its own: File, Open in new window."),
          every, "", "barMenu:File", 2, true, "two projects multiple windows" },
        { "referenceMatch", TR_NOOP ("Reference match and mastering"),
          TR_NOOP ("Compare your mix with a song you like, and master it on export: File, Export, Master."), every, "",
          "window:referenceMatch", 2, true, "mastering reference loudness" },
        { "extras", TR_NOOP ("LYNX extras and FL-exact"),
          TR_NOOP ("Every addition has a switch; the FL-exact button makes LYNX work exactly like FL Studio."), every, "", "settings:extras", 2,
          true, "options fl exact preferences" },
        { "customize", TR_NOOP ("Customize menus and toolbar"),
          TR_NOOP ("Hide or move menu items, change the toolbar and pin your favorite actions."), every, "", "window:customize", 2, true,
          "customize toolbar menus pin" },
        { "olderLynx", TR_NOOP ("Save for an older LYNX"), TR_NOOP ("Save a copy that an older version of LYNX SHARE can open."), every, "",
          "barMenu:File", 1, true, "compatibility downgrade" },
        { "trackOnly", TR_NOOP ("Track-only mode"),
          TR_NOOP ("In the Pattern layout, every instrument gets its own track and the Channel rack stays hidden."), pattern, "",
          "action:layout.trackOnly", 1, true, "instrument tracks" },
        { "moreSynths", TR_NOOP ("Tetra and LYNX Model"), TR_NOOP ("An FM synth, and physical models of mallets and bells."), every, "",
          "addPlugin:Tetra", 1, true, "fm synth physical modelling" },
        { "jsfx", TR_NOOP ("JSFX effects"), TR_NOOP ("Load REAPER's JSFX effect scripts from the Browser."), every, "", "panel:browser", 1, true,
          "reaper scripts" },
        { "ara", TR_NOOP ("ARA plugins"), TR_NOOP ("Edit an audio clip in Melodyne and other ARA plugins, right in the Playlist."),
          pattern | clipLaunch, "", "panel:playlist", 1, true, "melodyne ara" },
        { "offline", TR_NOOP ("Offline mode"), TR_NOOP ("One switch in Settings, General: no network connection at all."), every, "", "settings:general", 1, true,
          "privacy no internet" },

        // ---- new in 0.1.35 (from the CHANGELOG's 0.1.35 section; the "What's new" card lists them, best first)
        { "workLike", TR_NOOP ("Work like your old app"),
          TR_NOOP ("Help, Work like: FL Studio, Ableton Live or BandLab. The layout and plugin windows follow."), every, "0.1.35", "workLike", 3,
          true, "ableton switch layout coming from" },
        { "surround", TR_NOOP ("Surround Master"),
          TR_NOOP ("Mix in 5.1, 7.1 or 7.1.4 with the Surround Panner: the Master's output menu."), every, "0.1.35", "panel:mixer", 3, false,
          "5.1 7.1 atmos multichannel" },
        { "razor", TR_NOOP ("Razor edits"), TR_NOOP ("Draw a range over clips and automation, then move, copy or clear it."),
          pattern | clipLaunch, "0.1.35", "panel:playlist", 3, false, "reaper range selection" },
        { "exportFl", TR_NOOP ("Export to FL Studio with FL's plugins"),
          TR_NOOP ("FL effects made or edited in LYNX go to FL Studio as FL's own plugins, with their settings."), every, "0.1.35", "barMenu:File",
          3, false, "flp export" },
        { "pianoRollFl", TR_NOOP ("Infinite notes and Porta"), TR_NOOP ("The Piano roll has FL Studio's Infinite note length and Porta."),
          pattern, "0.1.35", "panel:pianoRoll", 2, false, "portamento glide length" },
        { "delta", TR_NOOP ("Delta listen"), TR_NOOP ("Hear only what one effect changes: its Mixer slot's menu."), every,
          "0.1.35", "panel:mixer", 2, false, "difference solo effect" },
        { "stepLengths", TR_NOOP ("Step length per row"), TR_NOOP ("Each Channel rack row can play 1/2 to 1/64 steps."), pattern, "0.1.35",
          "panel:channelRack", 2, false, "triplets step sequencer resolution" },
        { "remote", TR_NOOP ("Remote control"),
          TR_NOOP ("Control LYNX from TouchOSC or a phone: Settings, General, Remote control."), every, "0.1.35", "settings:general", 2, false,
          "osc phone tablet" },
        { "menuKeys", TR_NOOP ("Shortcuts with a menu open"),
          TR_NOOP ("A shortcut pressed while a menu is open closes it and runs."), every, "0.1.35", "", 1, false, "keys menu" },
    };
    return list;
}

// Discussion #486 (round 193d): false for the Tracker's entry while "Show the Tracker (LYNX)" is off
inline bool available (const Feature& f) noexcept { return trackerview::shown || std::string_view (f.id) != "tracker"; }

inline const Feature* find (std::string_view id)
{
    for (const auto& f : features())
        if (id == f.id)
            return &f;
    return nullptr;
}

// --- versions ---------------------------------------------------------------------------------------------------------
// "0.1.35", "0.1.35-beta", "v0.1.35" -> 0 * 1e6 + 1 * 1e3 + 35 (major.minor.patch; anything after is ignored; "" -> -1)
inline long versionNumber (std::string_view v) noexcept
{
    if (! v.empty() && (v.front() == 'v' || v.front() == 'V'))
        v.remove_prefix (1);
    long parts[3] { 0, 0, 0 };
    int part = 0;
    bool any = false;
    for (const auto c : v)
    {
        if (c >= '0' && c <= '9')
        {
            parts[part] = parts[part] * 10 + (c - '0');
            any = true;
        }
        else if (c == '.' && part < 2)
            ++part;
        else
            break;
    }
    return any ? parts[0] * 1000000L + parts[1] * 1000L + parts[2] : -1;
}

// What a profile has not seen yet: the entries that came after `lastSeen` (the version whose news it was shown last; ""
// = none recorded: only this version's) up to `running`, the newest version first, then by value. Empty: nothing to say.
inline std::vector<const Feature*> newSince (std::string_view lastSeen, std::string_view running)
{
    const auto now = versionNumber (running), seen = versionNumber (lastSeen);
    std::vector<const Feature*> out;
    for (const auto& f : features())
    {
        const auto v = versionNumber (f.since);
        if (v < 0 || v > now || ! available (f))
            continue;
        if (seen >= 0 ? v > seen : v == now)
            out.push_back (&f);
    }
    std::stable_sort (out.begin(), out.end(), [] (const Feature* a, const Feature* b) {
        const auto va = versionNumber (a->since), vb = versionNumber (b->since);
        return va != vb ? va > vb : a->value > b->value;
    });
    return out;
}

// --- "Try it" ---------------------------------------------------------------------------------------------------------
struct TryIt
{
    std::string kind;  // action, panel, window, guide, settings, barMenu, palette, addPlugin, addEffect, workLike, web ("" = none)
    std::string value;
};

inline TryIt parseTryIt (std::string_view text)
{
    if (text.empty())
        return {};
    if (text == "workLike")
        return { "workLike", "" };
    const auto colon = text.find (':');
    if (colon == std::string_view::npos || colon == 0)
        return {};
    TryIt t { std::string (text.substr (0, colon)), std::string (text.substr (colon + 1)) };
    static constexpr std::string_view kinds[] { "action", "panel", "window", "guide", "settings", "barMenu", "palette", "addPlugin", "addEffect", "web" };
    for (const auto k : kinds)
        if (t.kind == k)
            return (t.value.empty() && t.kind != "palette") ? TryIt {} : t;
    return {};
}

inline bool fits (const Feature& f, unsigned layoutBit) noexcept { return (f.layouts & layoutBit) != 0; }

// --- LYNX's own plugins (round 191u round 2, § b): the built-in instruments and effects made for LYNX SHARE, with no FL
// Studio native of the same name behind them (not FL's natives, not FL Studio Mobile's "Pocket" set, not the generic
// stand-ins of Live's devices). They carry the LYNX mark in the Tools guide, and the Add and mixer slot menus list them
// in their "LYNX SHARE" group (menus.lynxCategory); the Plugin picker's "LYNX" chip shows them. The names are the
// built-in plugins' own (core/Effects.cpp effectInfo, core/Generators.h), checked by tests/Discover191uTests.inc
// against website/_src/catalog.json's entries.
struct OwnPlugin
{
    const char* name;
    bool instrument;
};
inline constexpr OwnPlugin ownPlugins[] {
    { "Helix", true },           { "Tetra", true },           { "LYNX Model", true },     { "Braid", true },
    { "LYNX Tune", false },      { "Facet EQ", false },       { "Apex Limiter", false },  { "Crest Compressor", false },
    { "Echoform", false },       { "Epoch Verb", false },     { "Orbit", false },         { "Aether", false },
    { "Atrium", false },         { "Diptych", false },        { "Ember Saturator", false }, { "Foil Plate", false },
    { "Gemini Doubler", false }, { "Glow Leveler", false },   { "Halo", false },          { "Horizon", false },
    { "Hush De-esser", false },  { "Kiln Channel", false },   { "Lattice Mod", false },   { "Nebula", false },
    { "Prism Multiband", false }, { "Quell Denoiser", false }, { "Ridge Strip", false },  { "Sentry Gate", false },
    { "Shell Channel", false },  { "Spiral Echo", false },    { "Strike Shaper", false }, { "Fret Channel", false },
    { "Voice Shift", false },    { "Anvil Bus", false },      { "Corrode", false },       { "Soundboard", false },
    { "Platter", false },        { "Timeprism", false },      { "Harmonia", false },
};

inline bool isOwnPlugin (std::string_view name) noexcept
{
    for (const auto& p : ownPlugins)
        if (name == p.name)
            return true;
    return false;
}

// --- the start page's "Did you know" cards (§ b, surface 3) ------------------------------------------------------------
// What the profile keeps (did-you-know.txt): the cards shown, the oldest first; the cards closed with ×; whether the strip
// shows at all ("Show suggestions on the start page").
struct CardState
{
    std::vector<std::string> seen;   // ids, oldest first
    std::vector<std::string> closed; // ids closed with ×: never shown again
    bool show = true;
    std::vector<std::string> tipped; // round 191u (f1): the "Did you know" tips shown (each once ever)
};

inline std::string cardStateText (const CardState& s)
{
    std::string out = std::string ("show=") + (s.show ? "1" : "0") + "\n";
    for (const auto& id : s.seen)
        out += "seen=" + id + "\n";
    for (const auto& id : s.closed)
        out += "closed=" + id + "\n";
    for (const auto& id : s.tipped)
        out += "tip=" + id + "\n";
    return out;
}

inline CardState parseCardState (std::string_view text)
{
    CardState s;
    while (! text.empty())
    {
        const auto end = std::min (text.find ('\n'), text.size());
        auto line = text.substr (0, end);
        text.remove_prefix (std::min (end + 1, text.size()));
        while (! line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.remove_suffix (1);
        const auto eq = line.find ('=');
        if (eq == std::string_view::npos)
            continue;
        const auto key = line.substr (0, eq);
        const std::string value (line.substr (eq + 1));
        if (key == "show")
            s.show = value != "0";
        else if (value.empty() || find (value) == nullptr)
            continue; // (an id a later version dropped)
        else if (key == "seen" && std::find (s.seen.begin(), s.seen.end(), value) == s.seen.end())
            s.seen.push_back (value);
        else if (key == "closed" && std::find (s.closed.begin(), s.closed.end(), value) == s.closed.end())
            s.closed.push_back (value);
        else if (key == "tip" && std::find (s.tipped.begin(), s.tipped.end(), value) == s.tipped.end())
            s.tipped.push_back (value);
    }
    return s;
}

// The cards to show now, at most `count`: LYNX's own entries that fit the layout, have a Try it and were not closed;
// the never-seen ones first (highest value first, then the list's order), then the ones seen longest ago. Showing them
// moves them to the end of `seen` (noteShown), so the next start shows the next three.
inline std::vector<const Feature*> pickCards (const CardState& s, unsigned layoutBit, std::size_t count = 3)
{
    std::vector<const Feature*> fresh, old;
    for (const auto& f : features())
    {
        if (! f.own || ! fits (f, layoutBit) || *f.tryIt == 0 || ! available (f))
            continue;
        if (std::find (s.closed.begin(), s.closed.end(), f.id) != s.closed.end())
            continue;
        (std::find (s.seen.begin(), s.seen.end(), f.id) == s.seen.end() ? fresh : old).push_back (&f);
    }
    std::stable_sort (fresh.begin(), fresh.end(), [] (const Feature* a, const Feature* b) { return a->value > b->value; });
    const auto age = [&s] (const Feature* f) { return std::find (s.seen.begin(), s.seen.end(), f->id) - s.seen.begin(); };
    std::stable_sort (old.begin(), old.end(), [&age] (const Feature* a, const Feature* b) { return age (a) < age (b); });
    fresh.insert (fresh.end(), old.begin(), old.end());
    if (fresh.size() > count)
        fresh.resize (count);
    return fresh;
}

inline void noteShown (CardState& s, const std::vector<const Feature*>& shown)
{
    for (const auto* f : shown)
    {
        s.seen.erase (std::remove (s.seen.begin(), s.seen.end(), std::string (f->id)), s.seen.end());
        s.seen.push_back (f->id);
    }
}

inline void close (CardState& s, std::string_view id)
{
    if (std::find (s.closed.begin(), s.closed.end(), id) == s.closed.end())
        s.closed.emplace_back (id);
}

// --- round 191u (round 3, item f1): "Did you know" tips ----------------------------------------------------------------------
// A tip names one of LYNX's own features when what the user does shows it would help: each trigger counts its signal in the
// session and fires at `count`. At most one tip per session, at least 10 minutes after the start, never while playing or
// recording, each feature once ever (CardState::tipped); "No more tips", the hints off and the extra tips.didYouKnow stop them.
struct TipTrigger
{
    const char* signal;  // what the user did ("addSynth": an instrument added from Add / the rack's menu...)
    int count;           // the press that fires it, in one session
    const char* feature; // the entry it names
};
inline constexpr TipTrigger tipTriggers[] {
    { "addSynth", 3, "helix" },               // a third instrument added: LYNX's own wavetable synth
    { "openProject", 2, "newWindow" },        // a second project opened in one session: projects side by side
    { "exportAudio", 2, "referenceMatch" },   // a second audio export: mastering on export
};
inline constexpr double tipDelaySeconds = 600.0;

// The feature a signal's `count`-th press names (nullptr: none, or not this press)
inline const Feature* tipFor (std::string_view signal, int count)
{
    for (const auto& t : tipTriggers)
        if (signal == t.signal && count == t.count)
            return find (t.feature);
    return nullptr;
}
inline bool canTip (const CardState& s, const Feature& f, bool shownThisSession, double secondsSinceStart, bool busy)
{
    return ! shownThisSession && ! busy && secondsSinceStart >= tipDelaySeconds
           && std::find (s.tipped.begin(), s.tipped.end(), f.id) == s.tipped.end();
}
} // namespace lynx::featuremap
