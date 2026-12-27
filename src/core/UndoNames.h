#pragma once

// Round 190td (QUEUE 0.1.33 item 72, owner decision D2): undo step names per layout.
//   - the Pattern layout shows FL Studio 2026's names ("playlist move clip", "piano roll add note", "knob tweak (Tempo)");
//   - the Clip-launch layout shows Ableton Live 12's names ("Drop Clip(s)", "Change \"Track Volume\"");
//   - the Simple layout keeps LYNX's own names (core/History.cpp describeChange: "Edit clips", "Add notes: Pattern 1").
// FL's and Live's names stay in English in every language, as both apps show them; LYNX's are translated.
//
// Sources: FL 2026 and Live 12.4 observed live (rounds 190tb and 190td, /mnt/e/lynx-work/details033_190tb/s/CAPTURES.md
// and /mnt/e/lynx-work/details2_190td/s/CAPTURES.md) and FLEngine's gettext pool (details033_190tb/rea/lower.txt). An
// action FL (or Live) has no name for takes the closest wording of the same app (the table says which are captured).
//
// The code that edits names its action (AudioEngine::editSong's `action`, or AudioEngine::NamedEdit around it); an edit
// without one is named from what changed (describeChange's `action`). No JUCE here.

#include <cstdint>
#include <string>

#include "core/LayoutStyle.h"

#ifndef TR_NOOP
 #define TR_NOOP(text) text // marks a literal for translation (tools/i18n_keys.py scans core too)
#endif

namespace lynx::undonames
{
enum class Action : std::uint16_t
{
    none = 0,
    // Playlist clips
    clipAdd, clipMove, clipShift, clipResize, clipDelete, clipMute, clipFade, clipEdit, clipSlice, clipPaste, clipUnique,
    clipRename,
    // Playlist tracks
    trackName, trackMuteSolo, trackInsert, trackDelete, trackMove, trackHeight, trackEdit,
    // markers, time selection, arrangements
    markerAdd, markerDelete, markerMove, markerEdit, timeSelection, arrangementAdd, arrangementDelete, arrangementEdit,
    // Piano roll
    noteAdd, noteMove, noteResize, noteDelete, noteTranspose, noteShift, noteVelocity, noteVelocityUp, noteVelocityDown,
    noteQuantize, noteProperties, noteMute, notePaste, noteEdit,
    noteQuantizeFull, noteChop, noteGlue, noteRandomize, noteClone, // (round 190td, capture F5 / F1d)
    noteLegato, noteRotate, // (round 190yl, C-pianoRoll 7f56bb: the Tools menu's steps)
    // Channel rack steps and pattern events
    stepEdit, eventEdit,
    // patterns
    patternAdd, patternClone, patternDelete, patternName, patternLength, patternLoop, patternMove, patternSelect,
    patternMarkers, patternSlice,
    // channels
    channelAdd, channelClone, channelDelete, channelMove, channelName, channelMute, channelVolume, channelPan,
    channelSample, channelReplace, channelEdit, channelRoute, channelDeleteOne,
    // mixer
    insertAdd, insertRemove, insertMove, insertName, insertVolume, insertPan, insertMute, insertRouting, insertLatency,
    insertEdit, effectAdd, effectRemove, effectMove, effectReplace, effectTweak, effectsSwitch,
    insertState, // (round 190ua: a mixer track state dropped on another track)
    presetStep, presetSelect, // (round 190tn: a plugin wrapper's preset ◀ ▶ and its list)
    // automation clips
    pointAdd, pointDelete, pointMove, pointTension, pointCurve, automationEdit,
    // song
    tempo, swing, timeSignature, masterPitch, projectInfo, songMode,
    // FL's legacy pattern blocks, comping
    blocksEdit, compEdit,
    // round 190y0 (issue #426): range (razor) edits on chosen tracks, core/RangeEdit.h
    rangeDelete, rangeCut, rangePaste, rangeMove, rangeCopy, rangeDuplicate, rangeSplit,
    rangeStretch, // (round 190y2: Alt+drag of a range's edge)
    // round 190yl (C-clipGrid 7ac41c): the Clip-launch grid's own edits (Live's Session View words)
    clipCut, clipDuplicate, clipColour, trackDuplicate, trackInsertMidi, sceneInsert, sceneDuplicate, sceneDelete, sceneCapture,
    sceneEdit,
    // round 190yl (audit B7: lyrics fd8531, video tracks 38df29, chord pads 7ae5c0, tracker 47a05c, notes 283d6c): LYNX's
    // own panels' steps (FL and Live have no such panel: their names are in each app's form, FL's lowercase "verb object",
    // Live's "Change X" / its own Group Tracks, Ungroup Tracks, Split)
    lyricsEdit, lyricsPosition, notesEdit, chordPads, trackerView, trackerGroup, trackerUngroup,
    videoTrackAdd, videoTrackDelete, videoTrackEdit, videoClipAdd, videoClipEdit, videoClipSplit, videoClipDelete, videoSettings, exportedSections,
    // round 190yv (C-controlMenu f0e1ec): a control's value menu › Reset / Return to Default, Paste value (ui/ValueControl.cpp)
    valueReset, valuePaste,
    edit,  // anything else
    start, // the History's first row (FL: "Last reset")
    count
};

struct Names
{
    const char* fl;   // FL 2026, lowercase as its Edit menu shows it; may hold {0}
    const char* live; // Live 12, as its Edit menu shows it; may hold {0}; nullptr: LYNX's name
    // round 190y0: LYNX's own name (English, translated by the UI) when the step's action names it better than what
    // changed does (describeChange would say "Edit clips" for a range edit); nullptr: describeChange's
    const char* lynx = nullptr;
};

// The names of an action. {0} stands for ChangeLabel::arg where the name has it (FL: "knob tweak ({0} - Volume)").
// "c" marks a name seen in the app, "p" one read in FL's string pool, the rest are the closest wording of that app.
constexpr Names names (Action a) noexcept
{
    switch (a)
    {
        case Action::none:
        case Action::edit:
        case Action::count: break;
        // clips
        case Action::clipAdd: return { "playlist add clip", "Insert Clip" };                // c (A4) | c (190td L1)
        case Action::clipMove: return { "playlist move clip", "Drop Clip(s)" };                // c (A2) | c (L4.1)
        case Action::clipShift: return { "playlist shift clip", "Drop Clip(s)" };              // c (A9x) |
        case Action::clipResize: return { "playlist resize clip", "Change Clip Length" };     // c (190td F5, both ends) |
        case Action::clipDelete: return { "playlist delete clip", "Delete Clip(s)" };          // c (A8.2) | c (L4.2)
        case Action::clipMute: return { "mute/unmute clip", "Change \"Clip Activator\"" };    // c (A8.3) |
        case Action::clipFade: return { "edit clip fade", "Change Fade" };                     // p |
        case Action::clipEdit: return { "edit properties", "Change Value" };                   // p | c (L4.3)
        case Action::clipSlice: return { "playlist slice clip", "Split" };                     // c (190td F5) |
        case Action::clipPaste: return { "playlist paste", "Paste Clip(s)" };                          // c (190td F5) | c (190td L1)
        case Action::clipUnique: return { "make clip unique", "Change Value" };                // p |
        case Action::clipRename: return { "edit properties", "Change Value" };                 // p | c (L4.3)
        // tracks
        case Action::trackName: return { "name/color/icon playlist track(s)", "Change \"Track Name\"" };   // c (A7, A8.5) | c (190td L1)
        case Action::trackMuteSolo: return { "mute/unmute/solo playlist track(s)", "Change \"Speaker On\"" }; // p | c (190td L1)
        case Action::trackInsert: return { "insert playlist track(s)", "Insert Audio Track" };                    // p | c (190td L1)
        case Action::trackDelete: return { "delete playlist track(s)", "Delete Track(s)" };                 // p | c (190td L1)
        case Action::trackMove: return { "move playlist track(s)", "Move Track(s)" };                       // p | 
        case Action::trackHeight: return { "resize", "Change Track Height" };                               // p |
        case Action::trackEdit: return { "reset playlist track(s)", "Change Value" };                       // p |
        // markers
        case Action::markerAdd: return { "playlist add marker", "Add Locator" };       // c (A8.6) |
        case Action::markerDelete: return { "delete marker", "Delete Locator" };       // p |
        case Action::markerMove: return { "move marker", "Move Locator" };             // p |
        case Action::markerEdit: return { "marker edit", "Change Value" };             // p |
        case Action::timeSelection: return { "playlist selection", "Change Loop" };    // c (A3 History) |
        case Action::arrangementAdd: return { "add playlist arrangement", "Insert Scene" }; // | c (190td L1)
        case Action::arrangementDelete: return { "delete playlist arrangement", "Delete Scene(s)" };
        case Action::arrangementEdit: return { "rename playlist arrangement", "Change Value" };
        // notes
        case Action::noteAdd: return { "piano roll add note", "Draw Notes" };                 // c (B7.1) | c (190td L1)
        case Action::noteMove: return { "piano roll move note", "Move Notes" };              // c (B2, B7.2) | c (190td L1)
        case Action::noteResize: return { "piano roll resize note", "Modify Note Lengths" };    // c (B7.3) | c (190td L1)
        case Action::noteDelete: return { "piano roll delete note", "Delete Notes" };        // c (B7.5) | c (190td L1)
        case Action::noteTranspose: return { "piano roll transpose note", "Move Notes" }; // c (B3x) | c (190td L1: Up arrow)
        case Action::noteShift: return { "piano roll shift note", "Move Notes" };            // c (B3x) | c (190td L1)
        case Action::noteVelocity: return { "velocity edit", "Change Velocity" };             // c (B7.4) | c (190td L1)
        case Action::noteVelocityUp: return { "piano roll increase velocity", "Change Velocity" }; // c (B6) | c (190td L1)
        case Action::noteVelocityDown: return { "piano roll decrease velocity", "Change Velocity" }; // c (B6) | c (190td L1)
        case Action::noteQuantize: return { "piano roll quick quantize", "Quantize" };        // c (B7.6) | c (190td L1)
        case Action::noteProperties: return { "piano roll note properties edit", "Change Note(s)" }; // c (B5) |
        case Action::noteMute: return { "piano roll mute note", "Deactivate Note(s)" };        // c (190td F5) |
        case Action::notePaste: return { "piano roll paste", "Paste" };                        // c (190td F5) |
        case Action::noteQuantizeFull: return { "piano roll quantize", "Quantize" };           // c (190td F5) | c (190td L1)
        case Action::noteChop: return { "piano roll chopping", "Split" };                      // c (190td F5) |
        case Action::noteGlue: return { "piano roll glue", "Consolidate" };                    // c (190td F5) |
        case Action::noteRandomize: return { "piano roll randomize", "Change Note(s)" };       // c (190td F5) |
        case Action::noteClone: return { "piano roll clone note", "Duplicate" };               // c (190td F1d) | c (190td L1: Ctrl+D on notes)
        // round 190yl (C-pianoRoll 7f56bb): FL's Tools › Quick legato and the rotate tools ("legato", "rotate" in FL's pool);
        // Live's Clip › Legato; Live has no rotate in its MIDI editor: LYNX's name there
        case Action::noteLegato: return { "legato", "Legato", "Legato" };                         // p | (Live's command name)
        case Action::noteRotate: return { "rotate", "Recombine", "Rotate notes" };               // p | (Live 12's Recombine tool rotates)
        case Action::noteEdit: return { "piano roll edit note", "Change Note(s)" };
        case Action::stepEdit: return { "step seq edit", "Draw Notes" };                      // c (C2) | c (190td L1)
        case Action::eventEdit: return { "event edit", "Change Envelope" };                   // p |
        // patterns
        case Action::patternAdd: return { "insert pattern", "Insert MIDI Clip" };
        case Action::patternClone: return { "clone pattern(s)", "Duplicate Clip(s)" };                 // c (190td F5) | c (190td L1)
        case Action::patternDelete: return { "delete pattern(s)", "Delete Clip(s)" };          // p |
        case Action::patternName: return { "rename/color pattern(s)", "Change Value" };        // c (190td F5) |
        case Action::patternLength: return { "pattern length", "Change Loop Length" };         // p |
        case Action::patternLoop: return { "set pattern loop mode", "Change \"Loop\"" };       // p |
        case Action::patternMove: return { "move pattern(s)", "Drop Clip(s)" };                // p |
        case Action::patternSelect: return { "select pattern", "Select Clip" };               // p |
        case Action::patternMarkers: return { "marker edit", "Change Value" };                 // p |
        case Action::patternSlice: return { "slice", "Split" };                                // p |
        // channels
        case Action::channelAdd: return { "insert channel", "Insert MIDI Track" };                 // p | c (190td L1)
        case Action::channelClone: return { "clone channel(s)", "Duplicate" };                     // c (190td F5) | c (190td L1 form)
        case Action::channelDelete: return { "delete channels", "Delete Track(s)" };               // p (one channel: "delete channel <name>", 190td F5) | c (190td L1)
        case Action::channelMove: return { "move channels", "Move Track(s)" };                     // c (190td F5, Alt+Up) |
        case Action::channelName: return { "name/color/icon channel(s)", "Change \"Track Name\"" }; // c (C2) | c (190td L1)
        case Action::channelMute: return { "knob tweak (Mute / solo)", "Change \"Speaker On\"" }; // c (C2) | c (190td L1)
        case Action::channelVolume: return { "knob tweak (Channel volume)", "Change \"Track Volume\"" }; // c (C2 form) | c
        case Action::channelPan: return { "knob tweak (Channel panning)", "Change \"Track Panning\"" }; // c (C2) | c (190td L1)
        case Action::channelSample: return { "load channel sample", "Replace Sample" };           // c (C3) |
        case Action::channelReplace: return { "replace channel", "Replace Device" };               // p |
        case Action::channelEdit: return { "knob tweak", "Change Value" };                         // p |
        case Action::channelDeleteOne: return { "delete channel {0}", "Delete Track(s)" };         // c (190td F5: "delete channel Grv Kick 27") | c (190td L1)
        case Action::channelRoute: return { "knob tweak (Target mixer track)", "Change Output Routing" }; // c (190td F5) |
        // mixer
        case Action::insertAdd: return { "insert mixer track(s)", "Insert Return Track" };
        case Action::insertRemove: return { "reset mixer track(s)", "Delete Track(s)" };                   // p |
        case Action::insertMove: return { "move mixer track(s)", "Move Track(s)" };                         // p |
        case Action::insertName: return { "name/color/icon mixer track(s)", "Change \"Track Name\"" };     // c (D2) | c (190td L1)
        case Action::insertVolume: return { "knob tweak ({0} - Volume)", "Change \"Track Volume\"" };     // c (D2) | c (L4.4)
        case Action::insertPan: return { "knob tweak ({0} - Panning)", "Change \"Track Panning\"" };      // c (D2) | c (190td L1)
        case Action::insertMute: return { "mixer track mute / solo", "Change \"Speaker On\"" }; // c (190td F5) | c (190td L1)
        case Action::insertRouting: return { "mixer track(s) routing", "Change Output Routing" };          // c (190td F5) |
        case Action::insertLatency: return { "set mixer track latency", "Change \"Track Delay\"" };        // p |
        case Action::insertEdit: return { "knob tweak ({0})", "Change Value" };                             // c form |
        case Action::effectAdd: return { "insert effect plugin", "Insert Device" };                         // c (190td F5) | c (190td L1)
        case Action::effectRemove: return { "remove effect plugin", "Delete Device(s)" };                      // c (190td F5) | c (190td L1)
        case Action::effectMove: return { "move effect plugin", "Move Device" };                            // c (190td F5) |
        case Action::effectReplace: return { "replace effect plugin", "Replace Device" };                   // p |
        case Action::effectTweak: return { "knob tweak ({0})", "Change Value" };                            // c (D3 form) |
        // round 190to (item 96): the insert's effects switch (FL 2026's History after a click on the plug icon, raw a06;
        // FLEngine "enable/disable effect plugins"); Live has no such switch: its device activator's wording
        case Action::effectsSwitch: return { "enable/disable effect plugins", "Change \"Device On\"" };   // c (190to a06) | p
        // round 190ua (issue #370): FL's insert menu › File › "Save mixer track state as..." dropped on another track (FL 2026's
        // History, raw m04z); Live has no such drop: its Edit menu's word for it
        case Action::insertState: return { "load mixer state", "Paste" };                   // c (190ua m04z) |
        case Action::presetStep: return { "next/previous preset", "Replace Device" };   // c (190tn: FL's wrapper ◀ ▶, Edit menu) | (Live loads a preset as a new device)
        case Action::presetSelect: return { "select preset", "Replace Device" };        // c (190tn: a pick from FL's wrapper list) |
        // automation
        case Action::pointAdd: return { "automation add point", "Insert Breakpoint" };              // p |
        case Action::pointDelete: return { "automation delete point", "Delete Breakpoint" };       // p |
        case Action::pointMove: return { "automation move point", "Move Breakpoint" };             // p |
        case Action::pointTension: return { "automation move tension", "Change Curve" };           // p |
        case Action::pointCurve: return { "automation change point curve", "Change Curve" };       // p |
        case Action::automationEdit: return { "automation", "Change Envelope" };                   // p |
        // song
        case Action::tempo: return { "knob tweak (Tempo)", "Change \"Song Tempo\"" };              // c (C4) | c (190td L1)
        case Action::swing: return { "knob tweak (Main swing)", "Change \"Global Groove Amount\"" }; // c (190td F5) |
        case Action::timeSignature: return { "time signature", "Change Time Signature" };          // p |
        case Action::masterPitch: return { "knob tweak (Main pitch)", "Change Value" };            // c form |
        case Action::projectInfo: return { "edit properties", "Change Value" };                    // p |
        case Action::songMode: return { "pattern/song mode", "Change Value" };
        case Action::blocksEdit: return { "pattern", "Change Value" };                             // p |
        case Action::compEdit: return { "playlist", "Drop Clip(s)" };                              // p |
        // round 190y0 (issue #426): range (razor) edits. FL has none (a LYNX extra in its layout): FL's Playlist wording
        // ("playlist delete clip", "playlist paste"). Live: round 190y2 captured a time selection over four tracks in Live
        // 12's Arrangement (Patience demo, its Undo History, raw/l04-l10): Delete, Ctrl+D, Ctrl+E, Ctrl+X, Ctrl+V and a
        // drag / Ctrl+drag of the selected clips
        case Action::rangeDelete: return { "playlist delete range", "Delete Clip(s)", TR_NOOP ("Delete range") };      // | c (190y2 l04)
        case Action::rangeCut: return { "playlist cut range", "Cut Clip(s)", TR_NOOP ("Cut range") };                  // | c (190y2 l07)
        case Action::rangePaste: return { "playlist paste range", "Paste Clip(s)", TR_NOOP ("Paste range") };          // | c (190y2 l08)
        case Action::rangeMove: return { "playlist move range", "Drop Clip(s)", TR_NOOP ("Move range") };              // | c (190y2 l09)
        case Action::rangeCopy: return { "playlist copy range", "Drop Clip(s)", TR_NOOP ("Copy range") };              // | c (190y2 l10)
        case Action::rangeDuplicate: return { "playlist duplicate range", "Duplicate Clip(s)", TR_NOOP ("Duplicate range") }; // | c (190y2 l05)
        case Action::rangeSplit: return { "playlist split range", "Split", TR_NOOP ("Split at the range's edges") };   // | c (190y2 l06)
        // (round 190y2) Live's Arrangement has no stretch of a time selection (no edge handles: the Clip-launch layout
        // offers none); its clip length change is the closest name
        case Action::rangeStretch: return { "playlist stretch range", "Change Clip Length", TR_NOOP ("Stretch range") }; // | c form (190td F5)
        // round 190yl (C-clipGrid 7ac41c): the clip grid (Session View) edits. Live 12 captured in rounds 190tb / 190td
        // (CAPTURES.md L1, L4: "Duplicate Clip(s)", "Set Clip Color", "Insert MIDI Track", "Insert Scene"; "Cut Clip(s)" 190y2
        // l07); the scene names Live was not seen giving take its menu wording in the form of its other names. FL has no
        // clip launcher: its Playlist words of the same edits
        case Action::clipCut: return { "playlist cut", "Cut Clip(s)" };                         // | c (190y2 l07)
        case Action::clipDuplicate: return { "playlist duplicate clip", "Duplicate Clip(s)" };  // | c (190td L1 m1mc)
        case Action::clipColour: return { "edit properties", "Set Clip Color" };                 // p | c (190td)
        case Action::trackDuplicate: return { "clone playlist track(s)", "Duplicate Track(s)" };
        case Action::trackInsertMidi: return { "insert playlist track(s)", "Insert MIDI Track" }; // p | c (190td L1 w8mm)
        case Action::sceneInsert: return { "add playlist arrangement", "Insert Scene" };        // | c (190td L1 w123m)
        case Action::sceneDuplicate: return { "clone playlist arrangement", "Duplicate Scene(s)" };
        case Action::sceneDelete: return { "delete playlist arrangement", "Delete Scene(s)" };
        case Action::sceneCapture: return { "add playlist arrangement", "Capture and Insert Scene" }; // | Live's menu item
        case Action::sceneEdit: return { "rename playlist arrangement", "Change Value" };           // | c form (L4.3)
        case Action::lyricsEdit: return { "edit lyrics", "Change Lyrics", TR_NOOP ("Lyrics") };
        case Action::lyricsPosition: return { "lyrics position", "Change Lyric Position", TR_NOOP ("Lyric position") };
        case Action::notesEdit: return { "edit notes", "Change Notes", TR_NOOP ("@notes window: Notes") }; // (round 190zp: the memo window, not musical notes)
        case Action::chordPads: return { "edit chord pads", "Change Chord Pads", TR_NOOP ("Chord pads") };
        case Action::trackerView: return { "tracker view", "Change Tracker View", TR_NOOP ("Tracker view") };
        case Action::trackerGroup: return { "group tracker tracks", "Group Tracks", TR_NOOP ("Group tracks") };
        case Action::trackerUngroup: return { "ungroup tracker tracks", "Ungroup Tracks", TR_NOOP ("Ungroup tracks") };
        case Action::videoTrackAdd: return { "add video track", "Insert Video Track", TR_NOOP ("Add a video track") };
        case Action::videoTrackDelete: return { "delete video track", "Delete Video Track", TR_NOOP ("Delete video track") };
        case Action::videoTrackEdit: return { "edit video track", "Change Video Track", TR_NOOP ("Video track") };
        case Action::videoClipAdd: return { "add video clip", "Insert Video Clip", TR_NOOP ("Add video clip") };
        case Action::videoClipEdit: return { "edit video clip", "Change Video Clip", TR_NOOP ("Edit video clip") };
        case Action::videoClipSplit: return { "split video clip", "Split", TR_NOOP ("Split video clip") };
        case Action::videoClipDelete: return { "delete video clip", "Delete Video Clip", TR_NOOP ("Delete video clip") };
        case Action::exportedSections: return { "sections to export", "Choose Sections to Export", TR_NOOP ("Sections to export") };
        case Action::videoSettings: return { "video settings", "Change Video Settings", TR_NOOP ("Video settings") };
        // round 190yv (C-controlMenu f0e1ec): a control's value menu (an edit its caller names keeps that name). FL names every
        // control change "knob tweak" (as channelEdit; its menu's Reset and Paste value are such changes); Live's Return to
        // Default and a paste change the parameter: its generic name
        case Action::valueReset: return { "knob tweak", "Change Value", TR_NOOP ("Reset to default") }; // p |
        case Action::valuePaste: return { "knob tweak", "Change Value", TR_NOOP ("Paste value") };      // p |
        case Action::start: return { "last reset", nullptr };                                     // c (A8 History) | (Live has no list)
    }
    return { "edit", "Change Value" };
}

// The name an undo step shows in the layout `style`, in its app's own form: FL's lowercase in a menu ("Undo playlist
// move clip"), capitalised in a list (the History: "Playlist move clip"); Live's as it is. Empty in the Simple layout
// (the caller shows LYNX's translated name), and for Action::none. `arg` replaces {0}.
inline std::string inLayout (Action action, const std::string& arg, layoutstyle::Style style, bool list)
{
    if (style == layoutstyle::Style::simple || action == Action::none)
        return {};
    const auto n = names (action);
    const auto* name = style == layoutstyle::Style::clipLaunch ? n.live : n.fl;
    if (name == nullptr)
        return {};
    std::string text = name;
    if (const auto at = text.find ("{0}"); at != std::string::npos)
        text.replace (at, 3, arg);
    // FL's History row: the whole name in lower case, its first letter capitalised (round 190tv, FL 2026: "Knob tweak
    // (tempo)", "Knob tweak (target mixer track)"; 190tb: "Knob tweak (..k - volume)" for "knob tweak (KICK - Volume)")
    if (list && style == layoutstyle::Style::pattern && ! text.empty())
    {
        for (auto& c : text)
            if (c >= 'A' && c <= 'Z')
                c = (char) (c - 'A' + 'a');
        if (text[0] >= 'a' && text[0] <= 'z')
            text[0] = (char) (text[0] - 'a' + 'A');
    }
    return text;
}
} // namespace lynx::undonames
