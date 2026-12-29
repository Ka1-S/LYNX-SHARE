#include "core/KeyMap.h"
#include "core/TrackerShown.h"
#include "core/KeyText.h"
#include "core/ModifierMap.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include "core/SafeNumbers.h"

namespace lynx::keys
{
namespace
{
struct KeyName
{
    int key;
    const char* name;
};

const KeyName keyNames[] = {
    { space, "Space" },        { enter, "Enter" },     { escape, "Esc" },      { tab, "Tab" },           { backspace, "Backspace" },
    { del, "Delete" },         { insert, "Insert" },   { up, "Up" },           { down, "Down" },         { left, "Left" },
    { right, "Right" },        { pageUp, "PageUp" },   { pageDown, "PageDown" }, { home, "Home" },       { end, "End" },
    { numpadPlus, "Numpad +" }, { numpadMinus, "Numpad -" }, { numpadMultiply, "Numpad *" }, { numpadDivide, "Numpad /" },
    { numpad0, "Numpad 0" }, { numpad1, "Numpad 1" }, { numpad2, "Numpad 2" }, { numpad3, "Numpad 3" }, { numpad4, "Numpad 4" },
    { numpad5, "Numpad 5" }, { numpad6, "Numpad 6" }, { numpad7, "Numpad 7" }, { numpad8, "Numpad 8" }, { numpad9, "Numpad 9" },
};

std::string lower (std::string s)
{
    for (auto& c : s)
        c = (char) std::tolower ((unsigned char) c);
    return s;
}

std::string trim (const std::string& s)
{
    const auto a = s.find_first_not_of (" \t\r\n");
    const auto b = s.find_last_not_of (" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr (a, b - a + 1);
}

Chord chord (int key, std::uint8_t mods = none)
{
    return { key, mods };
}

std::vector<Action> makeActions()
{
    std::vector<Action> list {
        // transport and modes
        { "transport.playStop", TR_NOOP ("Play / stop (back to where playback started)"), Context::global, { chord (space) } },
        { "transport.pause", TR_NOOP ("Play / pause"), Context::global, { chord (space, ctrl) } },
        // FL 2026 (checked in FL, round 165s): Shift+Space stops and goes back to the start of the song / pattern, or
        // plays from there when stopped; the position clicked on a ruler is ignored (issue #11)
        { "transport.playFromStart", TR_NOOP ("Play, or stop at the start of the song or pattern"), Context::global, { chord (space, shift) } },
        // issue #195: FL's Home, "Move playback marker to start" (FL 2026 manual, Keyboard shortcuts › Playlist). Checked in
        // FL 2026 in round 190jz (shots fl-195-*): the Playlist and the Piano roll take Home, also while playing (the song
        // goes on from its start); with the Mixer or the Channel rack focused it does nothing. FL's ShortcutsModule has no
        // action for it: those two windows take the key themselves. The global action has no key of its own (bind one in
        // the shortcut editor; LYNX's W extra runs it).
        { "transport.toStart", TR_NOOP ("Move the playback marker to the start of the song or pattern"), Context::global, {} },
        { "transport.toggleMode", TR_NOOP ("Pattern / song mode"), Context::global, { chord ('L') }, true },
        { "transport.nextMarker", TR_NOOP ("Jump to the next song marker (Quantize song jumps while playing)"), Context::global, { chord (numpadMultiply, alt) } },
        { "transport.previousMarker", TR_NOOP ("Jump to the previous song marker"), Context::global, { chord (numpadDivide, alt) } },
        { "view.typingPiano", TR_NOOP ("Typing keyboard to piano on/off"), Context::global, { chord ('T', ctrl) } },
        // FL's Options › Switches › "Multilink to controllers" (OptionsToggleMultiLinkAction, Ctrl+J; round 177b-4)
        { "options.multilink", TR_NOOP ("Multilink to controllers on/off"), Context::global, { chord ('J', ctrl) } },
        { "view.toolbar", TR_NOOP ("Show or hide the toolbar panels"), Context::global, { chord (f11, ctrl) } },
        { "view.audioEditor", TR_NOOP ("Open the audio editor"), Context::global, {} },
        { "view.tempoTapper", TR_NOOP ("Tempo tapper (tap the tempo)"), Context::global, { chord (f5, ctrl) } },
        { "view.sampleBrowser", TR_NOOP ("Sample browser (separate window)"), Context::global, {} },
        // round 190tj (issue #358, LYNX's own; FL has no Notes window, so no key by default)
        { "view.notes", TR_NOOP ("Show or hide the Notes window (project, track, insert, marker and clip notes)"), Context::global, {} },
        // round 190zc-W (C-lyrics 6c6cf2): the Lyrics panel too, for a key of the user's (none by default; FL has none)
        { "view.lyrics", TR_NOOP ("Show or hide the Lyrics panel (the song's words, beside the Playlist)"), Context::global, {} },
        // round 177d (an FL wishlist item): solo the selected channel from any window, no key by default (bind one in
        // the shortcut editor); again = every channel plays (FL's channel solo)
        { "channel.soloSelected", TR_NOOP ("Solo the selected channel (from any window)"), Context::global, {} },
        // round 190an (CROSS-DAW F13): FL's Add › Automation for last tweaked parameter as a key action. FL gives it
        // no key (DFM Add_AutoLastMenu has no ShortCut and ShortcutsModule has no action for it), so none by default
        { "automation.lastTweaked", TR_NOOP ("Create automation clip for the last tweaked control"), Context::global, {} },
        // issue #275 (round 190qr, LYNX's own; FL has no key for these either): volume / pan automation of the selected
        // channel (with the Mixer focused: of the selected insert), as a clip, or a lane while Automation lanes is on. No
        // key by default (FL has none; Ctrl+Alt+P is Live's "Hide/Show Open Plug-In Windows"): bind them in the key editor
        { "automation.volume", TR_NOOP ("Create volume automation for the selected channel (Mixer: the selected insert)"), Context::global, {} },
        { "automation.pan", TR_NOOP ("Create pan automation for the selected channel (Mixer: the selected insert)"), Context::global, {} },

        // workspace panels
        { "panel.playlist", TR_NOOP ("Show, focus or hide the Playlist"), Context::global, { chord (f5) } },
        { "panel.channelRack", TR_NOOP ("Show, focus or hide the Channel Rack"), Context::global, { chord (f6) } },
        { "panel.pianoRoll", TR_NOOP ("Show, focus or hide the Piano Roll"), Context::global, { chord (f7) } },
        { "panel.browser", TR_NOOP ("Show, focus or hide the Browser"), Context::global, { chord (f8, alt) } },
        // FL's F8 (ShowPluginPickerAction, round 167o): opens the plugin picker, or closes it when it is open
        { "panel.quickAdd", TR_NOOP ("Quick-add palette: instruments and effects (press again to close)"), Context::global, {} },
        // FL's F8 (ShowPluginPickerAction, ShortCut 119): the Plugin picker view, again = closed (round 169k; the
        // quick-add palette that F8 opened since round 167o stays on the toolbar's plug button)
        { "view.pluginPicker", TR_NOOP ("Plugin picker: every generator and effect, the categories as tabs (press again to close)"), Context::global, { chord (f8) } },
        // FL's Ctrl+F8 (View › Project picker; round 190my): the patterns and channels in the picker's form, again = closed
        { "view.projectPicker", TR_NOOP ("Project picker: the patterns and channels (press again to close)"), Context::global, { chord (f8, ctrl) } },
        { "panel.mixer", TR_NOOP ("Show, focus or hide the Mixer"), Context::global, { chord (f9) } },
        // FL 2026's other window keys (its shortcut list, REA round 165a)
        { "view.pluginDatabase", TR_NOOP ("Plugin database (in the Browser)"), Context::global, { chord (f8, shift) } },
        // F10 / F11 toggle like FL's (round 167o, settingsKeyPress): Settings on another page switches to this one
        { "view.midiSettings", TR_NOOP ("MIDI settings (press again to close)"), Context::global, { chord (f10) } },
        { "view.projectInfo", TR_NOOP ("Project info (press again to close)"), Context::global, { chord (f11) } },
        // Issue #181 (LYNX's own, beside FL's F10 / F11): Ctrl+, (Cmd+, on macOS), the settings key of most apps. It opens
        // Settings on the page shown last (General at first) and closes it when it is open.
        { "view.settings", TR_NOOP ("Settings (press again to close)"), Context::global, { chord (',', ctrl) } },
        { "view.closeWindows", TR_NOOP ("Close all windows (plugins, channel settings, tools)"), Context::global, { chord (f12) } },
        // Round 183a: the Clip-launch workflow's detail view, with the reference DAW's keys (its View menu, Live 12.4
        // [SHOT] detail183a/live/d05). They do nothing in Pattern workflow, where the keys keep their old meaning.
        { "view.detailToggle", TR_NOOP ("Clip-launch workflow: show or hide the detail view"), Context::global, { chord ('L', ctrl | alt) } },
        { "view.detailClip", TR_NOOP ("Clip-launch workflow: clip view"), Context::global, { chord ('3', ctrl | alt) } },
        { "view.detailDevices", TR_NOOP ("Clip-launch workflow: device view"), Context::global, { chord ('4', ctrl | alt) } },
        { "view.detailSwitch", TR_NOOP ("Clip-launch workflow: switch between clip view and device view"), Context::global, { chord (tab, shift) } },
        // Round 190jn (design190ia CL-23, DL-64): Live's ? key (Shift+/) shows or hides its Info View
        { "view.detailInfo", TR_NOOP ("Clip-launch workflow: show or hide the Info View"), Context::global, { chord ('/', shift) } },
        // Round 190ce: the reference DAW's hot-swap key (its lesson "Hot-Swapping Presets": Q links the Browser to the
        // selected device and Q again ends it; docs/analise/REA_rodada190ce.md §2). The typing keyboard keeps Q while on.
        { "view.hotSwap", TR_NOOP ("Hot-swap: link the Browser to the selected device, instrument or sample (again: end)"), Context::global, { chord ('Q') } },
        { "view.closePluginWindows", TR_NOOP ("Close all plugin windows"), Context::global, { chord (f12, alt) } },
        // FL's CloseAllUnfocusedWindowsAction (Ctrl+F12) and ShowTouchControllerAction (Alt+F7), round 167o
        { "view.closeUnfocusedWindows", TR_NOOP ("Close all windows except the focused one"), Context::global, { chord (f12, ctrl) } },
        // FL's AlignAllChannelEditorsAction, ShortCut 8315 = Shift+F12 (round 169k)
        { "view.alignChannelEditors", TR_NOOP ("Align all channel editors"), Context::global, { chord (f12, shift) } },
        { "view.touchKeyboard", TR_NOOP ("Show or hide the Touch keyboard"), Context::global, { chord (f7, alt) } },
        // round 190pm (research190oe P19): Fill for the notes' Conditions; no default key (Settings › Keys, the palette)
        { "transport.fill", TR_NOOP ("Fill on or off (notes with a Fill condition)"), Context::global, {} },
        // round 190nw (0.1.31): LYNX's tracker editor (a view of the patterns' notes). Round 190ob: Shift+F7, beside FL's
        // F7 (Piano roll), the other view of the same notes. FL 2026 has no Shift+F7: its ShortcutsModule binds none
        // (DFM dump of round 167j: F7 Piano roll, Alt+F7 Touch controller only) and FL did nothing on it in the live
        // check (round 190ob, /mnt/e/lynx-work/190ob); no LYNX key uses it in any context.
        { "view.tracker", TR_NOOP ("Show or hide the Tracker (the pattern's notes as rows and channels)"), Context::global, { chord (f7, shift) } },
        { "panel.maximisePlaylist", TR_NOOP ("Maximize or restore the Playlist"), Context::global, { chord (enter) } },

        // patterns
        { "pattern.next", TR_NOOP ("Next pattern"), Context::global, { chord (numpadPlus) } },
        { "pattern.previous", TR_NOOP ("Previous pattern"), Context::global, { chord (numpadMinus) } },
        { "pattern.nextEmpty", TR_NOOP ("Next empty pattern (and name it)"), Context::global, { chord (f4) } },
        { "pattern.firstEmpty", TR_NOOP ("First empty pattern (and name it)"), Context::global, { chord (f4, shift) } },
        { "pattern.nextEmptyNoName", TR_NOOP ("Next empty pattern (no naming)"), Context::global, { chord (f4, ctrl) } },
        { "pattern.rename", TR_NOOP ("Rename and color the pattern"), Context::global, { chord (f2) } },
        { "pattern.insert", TR_NOOP ("Insert an empty pattern before the current one"), Context::global, { chord (insert, ctrl | shift) } },
        // (round 190ri: Alt+C was a second key; in FL it is the Playlist's Slice tool while the typing keyboard is on, findToolWithAlt)
        { "pattern.clone", TR_NOOP ("Clone the current pattern"), Context::global, { chord ('C', ctrl | shift) } },
        { "pattern.delete", TR_NOOP ("Delete the current pattern"), Context::global, { chord (del, ctrl | shift) } },
        { "pattern.moveUp", TR_NOOP ("Move the current pattern up"), Context::global, { chord (up, ctrl | shift) } },
        { "pattern.moveDown", TR_NOOP ("Move the current pattern down"), Context::global, { chord (down, ctrl | shift) } },
        // FL's Patterns › Open in project browser (PSPatPBMenu, ShortCut 24656 = Ctrl+Shift+P; round 190vt, QW-F4): the key
        // round 190on kept free for it
        { "pattern.openInBrowser", TR_NOOP ("Open the current pattern in the project browser"), Context::global, { chord ('P', ctrl | shift) } },

        // recording
        { "transport.record", TR_NOOP ("Recording on/off"), Context::global, { chord ('R') } },
        { "transport.metronome", TR_NOOP ("Metronome on/off"), Context::global, { chord ('M', ctrl) } },
        { "record.countIn", TR_NOOP ("Count-in before recording on/off"), Context::global, { chord ('P', ctrl) } },
        { "record.waitForInput", TR_NOOP ("Recording waits for the first note on/off"), Context::global, { chord ('I', ctrl) } },
        // round 170e3: FL's Options › Blend recorded notes (Ctrl+B), Loop record and Step edit (Ctrl+E) [DFM ShortcutsModule]
        { "record.blend", TR_NOOP ("Blend recorded notes on/off (off: replace)"), Context::global, { chord ('B', ctrl) } },
        { "record.loop", TR_NOOP ("Loop record on/off"), Context::global, {} },
        { "record.stepEdit", TR_NOOP ("Step edit on/off"), Context::global, { chord ('E', ctrl) } },
        // round 190xr: FL's step edit keys (manual "Step edit": Number pad * skips forward, / steps back); they act only
        // while Step edit is on and the transport is stopped, and pass the key on otherwise
        { "record.stepSkip", TR_NOOP ("Step edit: skip forward a step (a rest; held notes get longer)"), Context::global, { chord (numpadMultiply) } },
        { "record.stepBack", TR_NOOP ("Step edit: step back"), Context::global, { chord (numpadDivide) } },
        { "record.punch", TR_NOOP ("Punch in/out on the loop region on/off"), Context::global, {} },
        { "record.quickAudio", TR_NOOP ("Record audio now: arm the selected insert and record (press again to stop)"), Context::global, { chord ('R', shift) } },
        { "record.captureMidi", TR_NOOP ("Capture MIDI: the notes just played without recording into the pattern"), Context::global, { chord ('R', ctrl | shift | alt) } },
        // LYNX extra (round 190op, P7; Live 13's "Capture Automation"): no default key, FL's and Live 12's lists stay free
        { "record.captureAutomation", TR_NOOP ("Capture automation: the moves just made without recording become automation"), Context::global, {} },

        // files and history
        { "file.new", TR_NOOP ("New project"), Context::global, { chord ('N', ctrl) } },
        { "file.open", TR_NOOP ("Open project"), Context::global, { chord ('O', ctrl) } },
        { "file.save", TR_NOOP ("Save project"), Context::global, { chord ('S', ctrl) } },
        { "file.saveAs", TR_NOOP ("Save project as"), Context::global, { chord ('S', ctrl | shift) } },
        { "file.saveNewVersion", TR_NOOP ("Save new version (Song_2, Song_3...)"), Context::global, { chord ('S', ctrl | alt) } },
        // issue #286 (round 190rc, LYNX extra; FL's File menu has no such item): the saved project's folder in the file
        // manager. No default key
        { "file.openProjectFolder", TR_NOOP ("Open the project's folder in the file manager"), Context::global, {} },
        // issue #366 (round 190tp, LYNX's own): File › Import › Audio file... No default key: Insert is FL's "Slice clip at
        // the mouse" in the Playlist (FL 2026's shortcut list)
        { "file.importAudio", TR_NOOP ("Import audio file..."), Context::global, {} },
        // FL's File › Recent projects: Alt+1 … Alt+0 open the ten most recent (FL manual, File menu; round 190ih)
        { "file.recent1", TR_NOOP ("Open recent project 1"), Context::global, { chord ('1', alt) } },
        { "file.recent2", TR_NOOP ("Open recent project 2"), Context::global, { chord ('2', alt) } },
        { "file.recent3", TR_NOOP ("Open recent project 3"), Context::global, { chord ('3', alt) } },
        { "file.recent4", TR_NOOP ("Open recent project 4"), Context::global, { chord ('4', alt) } },
        { "file.recent5", TR_NOOP ("Open recent project 5"), Context::global, { chord ('5', alt) } },
        { "file.recent6", TR_NOOP ("Open recent project 6"), Context::global, { chord ('6', alt) } },
        { "file.recent7", TR_NOOP ("Open recent project 7"), Context::global, { chord ('7', alt) } },
        { "file.recent8", TR_NOOP ("Open recent project 8"), Context::global, { chord ('8', alt) } },
        { "file.recent9", TR_NOOP ("Open recent project 9"), Context::global, { chord ('9', alt) } },
        { "file.recent10", TR_NOOP ("Open recent project 10"), Context::global, { chord ('0', alt) } },
        // round 190xt (audit UX-exportDialog-A23): FL's Ctrl+R renders a Wave file (File › Export › Wave file...);
        // "Last exported format(s)..." (file.export) has no key in FL (REA_rodada139 B1, REA_rodada167j-gaps)
        { "file.export", TR_NOOP ("Export audio"), Context::global, {} },
        { "file.exportWav", TR_NOOP ("Export a Wave file"), Context::global, { chord ('R', ctrl) } },
        { "file.exportMp3", TR_NOOP ("Export an MP3 file"), Context::global, { chord ('R', ctrl | shift) } },
        { "file.exportMidi", TR_NOOP ("Export a MIDI file"), Context::global, { chord ('M', ctrl | shift) } },
        // FL's File › Export › Master... (FileExportMasterAction, Ctrl+Alt+M; REA round 168e)
        { "file.exportMaster", TR_NOOP ("Export and master the project"), Context::global, { chord ('M', ctrl | alt) } },
        // issue #378 (round 190uk): FL's Alt+F4, "Close FL Studio" (FL manual, Window navigation: Alt/Opt+F4), as File › Exit:
        // the save question first. Also the system's Alt+F4 on Windows and Linux (core/OsKeys.h); a detached window's Alt+F4
        // closes that window only (the system's way)
        { "file.exit", TR_NOOP ("Exit LYNX SHARE (asks to save the changes first)"), Context::global, { chord (f4, alt) } },
        // FL's Tools › Consolidate playlist selection (EERenderPLSelectionLengthAction Ctrl+Alt+C, EEPLRenderSongLengthAction
        // Ctrl+Shift+Alt+C; REA round 168e)
        { "tools.consolidateSelection", TR_NOOP ("Consolidate playlist selection (from selection start)"), Context::global, { chord ('C', ctrl | alt) } },
        { "tools.consolidateSelectionSongStart", TR_NOOP ("Consolidate playlist selection (from song start)"), Context::global, { chord ('C', ctrl | shift | alt) } },
        { "edit.undo", TR_NOOP ("Undo"), Context::global, { chord ('Z', ctrl) } },
        // FL's Edit › "Undo backwards" (EditUndoBackwardsAction, Ctrl+Alt+Z; round 167k): one more step back
        { "edit.undoBackwards", TR_NOOP ("Undo backwards"), Context::global, { chord ('Z', ctrl | alt) } },
        { "edit.redo", TR_NOOP ("Redo"), Context::global, { chord ('Y', ctrl), chord ('Z', ctrl | shift) } },
        // FL's Tools › Macros › Stop sound (MacroStopSoundAction, Ctrl+H; round 170h2): the Undo history moved to
        // Ctrl+Alt+H, free in FL and in LYNX
        { "edit.history", TR_NOOP ("Undo history"), Context::global, { chord ('H', ctrl | alt) } },
        { "tools.stopSound", TR_NOOP ("Stop sound (all notes off)"), Context::global, { chord ('H', ctrl) } },
        { "help.shortcuts", TR_NOOP ("Shortcut sheet (press again to close)"), Context::global, { chord (f1) } },
        // issue #296 (round 192e, LYNX extra): while it is held, the whole hint of the control under the mouse. Not a lone Alt or
        // Shift (they change drags and snapping, and Windows' menus take Alt); FL has no Shift+F1 (F1 and Alt+F1 only)
        { "help.fullHint", TR_NOOP ("Hold to read the full hint of the control under the mouse"), Context::global, { chord (f1, shift) } },
        // #228 (round 190nq, LYNX extra): the action search. "?" opens it wherever the Clip-launch Info View (Live's "?")
        // doesn't use the key (MainComponent::keyPressed); no other key until the user gives it one
        { "help.searchActions", TR_NOOP ("Search every LYNX action and run it"), Context::global, {} },
        // round 190vg (LYNX's own): the Tools guide, every window, tool, instrument and effect with Show me; no key of its own
        { "help.toolsGuide", TR_NOOP ("Tools guide: every window, tool, instrument and effect, with Show me"), Context::global, {} },
        // round 190vj (LYNX's own): Tools › Analyse sample... (tempo, key, Camelot, length, loudness; Use in project); no key
        { "tools.analyseSample", TR_NOOP ("Analyze sample: the tempo, key and loudness of an audio file, and use them in the project"), Context::global, {} },
        // round 193c (issue #548, LYNX's own): Tools › Convert audio files...; no key
        { "tools.convertAudio", TR_NOOP ("Convert audio files: many at once into one format, without a project"), Context::global, {} },
        // round 190wr (audit W2 X5: the audio clip menu's smart tools were found only there): the same on the selected
        // audio clip, for the command palette and the Tools guide; no keys of their own
        { "tools.extractStems", TR_NOOP ("Extract stems from the selected audio clip: drums, bass, instruments and vocals on new tracks"), Context::global, {} },
        { "tools.convertToMidi", TR_NOOP ("Convert the selected audio clip to MIDI notes"), Context::global, {} },
        { "tools.sliceToMidiTrack", TR_NOOP ("Slice the selected audio clip to a new MIDI track"), Context::global, {} },
        { "tools.detectTempo", TR_NOOP ("Detect the tempo of the selected audio clip"), Context::global, {} },
        { "tools.detectKey", TR_NOOP ("Detect the key of the selected audio clip (Analyze sample)"), Context::global, {} },
        { "tools.detectChords", TR_NOOP ("Detect the chords of the selected audio clip to the Chord lane"), Context::global, {} },
        { "tools.autoWarp", TR_NOOP ("Auto-warp the selected audio clip to the project's tempo"), Context::global, {} },
        // round 190on (research190oe P2, owner decision O-2): the command palette — the same box with the menus, the LYNX
        // extras, the Settings pages and the recent projects. O-2's keys are all taken: Ctrl+Shift+P is FL's "Open in
        // project browser" (its Patterns menu; live check 190on), Ctrl+Shift+Space starts FL's playback (live check) and
        // is Live 12's "Move Insert Marker to Playhead Position", Ctrl+Alt+P Live's "Hide/Show Open Plug-In Windows". The
        // first free one: Ctrl+Shift+Y — in no list of Live 12's (its manual's chapter 42), nothing in FL 2026 with the
        // Playlist, Channel rack, Piano roll, Mixer or Browser focused (live check 190on), free in LYNX
        { "view.commandPalette", TR_NOOP ("Command palette: find and run any command, menu item, LYNX extra or setting"), Context::global, { chord ('Y', ctrl | shift) } },
        // round 190xm (LYNX's own, no default keys): #449 File › Start page... and #453 Options › Manage shortcuts... as actions
        // to bind and pin (again: closes them), #458 the pin pages
        { "view.startPage", TR_NOOP ("Start page: the recent projects and templates (press again to close)"), Context::global, {} },
        { "view.shortcutManager", TR_NOOP ("Manage shortcuts (press again to close)"), Context::global, {} },
        { "view.pinPageNext", TR_NOOP ("Pinned actions: next page"), Context::global, {} },
        { "view.pinPagePrevious", TR_NOOP ("Pinned actions: previous page"), Context::global, {} },
        { "browser.search", TR_NOOP ("Search the Browser"), Context::global, { chord ('F', ctrl) } },

        // Channel Rack (focused)
        { "rack.selectPrevious", TR_NOOP ("Select the channel above"), Context::channelRack, { chord (up) } },
        { "rack.selectNext", TR_NOOP ("Select the channel below"), Context::channelRack, { chord (down) } },
        { "rack.extendUp", TR_NOOP ("Extend the selection up"), Context::channelRack, { chord (up, shift) } },
        { "rack.extendDown", TR_NOOP ("Extend the selection down"), Context::channelRack, { chord (down, shift) } },
        { "rack.moveUp", TR_NOOP ("Move the selected channels up"), Context::channelRack, { chord (up, alt) } },
        { "rack.moveDown", TR_NOOP ("Move the selected channels down"), Context::channelRack, { chord (down, alt) } },
        { "rack.selectAll", TR_NOOP ("Select all channels"), Context::channelRack, { chord ('A', ctrl) } },
        { "rack.clone", TR_NOOP ("Clone the selected channels"), Context::channelRack, { chord ('C', alt) } },
        { "rack.deleteSelected", TR_NOOP ("Delete the selected channels"), Context::channelRack, { chord (del, alt) } },
        // issue #390 (round 190ut): the LYNX extras of a multi-selection's knobs and mute switches (core/RackGroup.h); no key
        { "rack.shiftDragSelection", TR_NOOP ("Channel rack: Shift+drag on a knob moves every selected channel's, on/off (LYNX)"), Context::channelRack, {} },
        { "rack.selectionControls", TR_NOOP ("Channel rack: knobs and mute switches act on every selected channel, on/off (LYNX)"), Context::channelRack, {} },
        // FL's Edit › Cut / Copy / Paste with the rack focused (REA round 170a §1): the selected channels' steps and notes
        { "rack.cut", TR_NOOP ("Cut the selected channels' steps"), Context::channelRack, { chord ('X', ctrl) } },
        { "rack.copy", TR_NOOP ("Copy the selected channels' steps"), Context::channelRack, { chord ('C', ctrl) } },
        { "rack.paste", TR_NOOP ("Paste steps into the selected channels"), Context::channelRack, { chord ('V', ctrl) } },
        { "rack.sendToInserts", TR_NOOP ("Route to free mixer track"), Context::channelRack, { chord ('L', ctrl) } },
        { "rack.graphEditor", TR_NOOP ("Step graph lanes on/off"), Context::channelRack, { chord ('K', ctrl) } },
        { "rack.pianoRollView", TR_NOOP ("Piano-roll view of all channels on/off"), Context::channelRack, {} },
        { "rack.follow", TR_NOOP ("Follow the playhead (page along with the playing step) on/off"), Context::channelRack, {} },
        { "rack.groupSelected", TR_NOOP ("Put the selected channels in a new filter group"), Context::channelRack, { chord ('G', alt) } },
        // issue #201 (round 190ll): the channel menu's "Rename and color... F2" with the rack focused (a new colour goes to
        // every selected channel)
        { "rack.rename", TR_NOOP ("Rename and color the selected channel"), Context::channelRack, { chord (f2) } },
        // issue #220 (round 190ng): F3 opens the icon picker (FL has no key for it; in FL's name dialog the icon is F5)
        { "rack.changeIcon", TR_NOOP ("Change the selected channel's icon"), Context::channelRack, { chord (f3) } },
        { "rack.rotateLeft", TR_NOOP ("Rotate the selected channels' steps left"), Context::channelRack, { chord (left, ctrl | shift) } },
        { "rack.rotateRight", TR_NOOP ("Rotate the selected channels' steps right"), Context::channelRack, { chord (right, ctrl | shift) } },
        // FL's Channel rack (manual "Channel Rack › Filter"; round 190ld, DE-37): Page Up / Page Down = the previous / next
        // filter group, in the group menu's order
        { "rack.filterPrevious", TR_NOOP ("Previous filter group"), Context::channelRack, { chord (pageUp) } },
        { "rack.filterNext", TR_NOOP ("Next filter group"), Context::channelRack, { chord (pageDown) } },
        // FL 2026's Channel rack menu › Options › "Show mixer track selectors" (Alt+M) (round 190ld, DE-26)
        { "rack.mixerSelectors", TR_NOOP ("Show mixer track selectors"), Context::channelRack, { chord ('M', alt) } },
        // FL's Channel rack menu › Options › "Zip selected" (Alt+Z) / "Unzip all" (Alt+U) (round 190mk, DE-38)
        { "rack.zipSelected", TR_NOOP ("Zip selected"), Context::channelRack, { chord ('Z', alt) } },
        { "rack.unzipAll", TR_NOOP ("Unzip all"), Context::channelRack, { chord ('U', alt) } },
        { "rack.restretchAll", TR_NOOP ("Restretch all"), Context::channelRack, { chord ('R', ctrl | alt) } }, // (round 190mp, DE-38)

        // Piano Roll (focused): tool dialogs and zoom
        { "pianoRoll.toStart", TR_NOOP ("Move the playback marker to start"), Context::pianoRoll, { chord (home) } }, // (issue #195)
        { "pianoRoll.arpeggiate", TR_NOOP ("Arpeggiate..."), Context::pianoRoll, { chord ('A', alt) } },
        { "pianoRoll.strum", TR_NOOP ("Strum..."), Context::pianoRoll, { chord ('S', alt) } },
        { "pianoRoll.flip", TR_NOOP ("Flip..."), Context::pianoRoll, { chord ('Y', alt) } },
        { "pianoRoll.randomise", TR_NOOP ("Randomize..."), Context::pianoRoll, { chord ('R', alt) } },
        { "pianoRoll.scaleLevels", TR_NOOP ("Scale levels..."), Context::pianoRoll, { chord ('X', alt) } },
        { "pianoRoll.limit", TR_NOOP ("Limit to a range..."), Context::pianoRoll, { chord ('K', alt) } },
        // the other tools with FL's keys (REA round 143: the piano roll Tools menu)
        { "pianoRoll.quantize", TR_NOOP ("Quantize..."), Context::pianoRoll, { chord ('Q', alt) } },
        { "pianoRoll.chop", TR_NOOP ("Chop..."), Context::pianoRoll, { chord ('U', alt) } },
        // round 190hr: the reference's clip editor keys, acting only in the Clip-launch layout's docked editor (core/LiveGrid.h)
        { "pianoRoll.liveGridNarrower", TR_NOOP ("Clip-launch editor: narrow the grid"), Context::pianoRoll, { chord ('1', ctrl) } },
        { "pianoRoll.liveGridWider", TR_NOOP ("Clip-launch editor: widen the grid"), Context::pianoRoll, { chord ('2', ctrl) } },
        { "pianoRoll.liveGridTriplet", TR_NOOP ("Clip-launch editor: triplet grid"), Context::pianoRoll, { chord ('3', ctrl) } },
        { "pianoRoll.liveGridSnap", TR_NOOP ("Clip-launch editor: snap to grid"), Context::pianoRoll, { chord ('4', ctrl) } },
        { "pianoRoll.liveGridFixed", TR_NOOP ("Clip-launch editor: fixed or adaptive grid"), Context::pianoRoll, { chord ('5', ctrl) } },
        { "pianoRoll.liveQuantize", TR_NOOP ("Clip-launch editor: quantize"), Context::pianoRoll, { chord ('U', ctrl) } },
        { "pianoRoll.liveQuantizeSettings", TR_NOOP ("Clip-launch editor: quantize settings..."), Context::pianoRoll, { chord ('U', ctrl | shift) } },
        { "pianoRoll.flam", TR_NOOP ("Flam..."), Context::pianoRoll, { chord ('F', alt) } },
        { "pianoRoll.claw", TR_NOOP ("Claw machine..."), Context::pianoRoll, { chord ('W', alt) } },
        { "pianoRoll.lfo", TR_NOOP ("LFO..."), Context::pianoRoll, { chord ('O', alt) } },
        { "pianoRoll.articulate", TR_NOOP ("Articulate..."), Context::pianoRoll, { chord ('L', alt) } },
        { "pianoRoll.riffMachine", TR_NOOP ("Riff machine..."), Context::pianoRoll, { chord ('E', alt) } },
        { "pianoRoll.chordProgression", TR_NOOP ("Generate chord progression..."), Context::pianoRoll, { chord ('P', alt) } },
        // LYNX's Chord helper (round 190mc, discussion #105): no key of its own (FL has no such tool; the user may give it one)
        { "pianoRoll.chordHelper", TR_NOOP ("Chord helper..."), Context::pianoRoll, {} },
        // FL's "Run last script again" (Piano roll scripts, round 190as)
        { "pianoRoll.runLastScript", TR_NOOP ("Run last script again"), Context::pianoRoll, { chord ('Y', ctrl | alt) } },
        // note colours and the Select menu (REA round 153: FL's keys from its piano roll manual)
        { "pianoRoll.colourSelected", TR_NOOP ("Color the selected notes with the note color"), Context::pianoRoll, { chord ('C', alt) } },
        { "pianoRoll.selectByColour", TR_NOOP ("Select the notes of the same color"), Context::pianoRoll, { chord ('C', shift) } },
        { "pianoRoll.invertSelection", TR_NOOP ("Invert the note selection"), Context::pianoRoll, { chord ('I', shift) } },
        // round 190ta (the 0.1.33 REA gap-hunt): FL's editor-wide EESelAroundSelAction / EESelPrevAction / EESelNextAction
        // (ShortCut 0x400D Ctrl+Enter, 0x4025 Ctrl+Left, 0x4027 Ctrl+Right; the Piano roll's Select menu, pianoroll-0227..0229),
        // as the Playlist's playlist.selectTimeAround / timePrevious / timeNext
        { "pianoRoll.selectTimeAround", TR_NOOP ("Select time around selection"), Context::pianoRoll, { chord (enter, ctrl) } },
        { "pianoRoll.timePrevious", TR_NOOP ("Select previous time"), Context::pianoRoll, { chord (left, ctrl) } },
        { "pianoRoll.timeNext", TR_NOOP ("Select next time"), Context::pianoRoll, { chord (right, ctrl) } },
        { "pianoRoll.groupNotes", TR_NOOP ("Group the selected notes"), Context::pianoRoll, { chord ('G', shift) } },
        { "pianoRoll.ungroupNotes", TR_NOOP ("Ungroup the selected notes"), Context::pianoRoll, { chord ('G', alt) } },
        { "pianoRoll.zoomIn", TR_NOOP ("Zoom in"), Context::pianoRoll, { chord (pageUp) } },
        { "pianoRoll.zoomOut", TR_NOOP ("Zoom out"), Context::pianoRoll, { chord (pageDown) } },
        { "pianoRoll.zoom1", TR_NOOP ("Zoom: one bar"), Context::pianoRoll, { chord ('1', shift) }, true },
        { "pianoRoll.zoom2", TR_NOOP ("Zoom: four bars"), Context::pianoRoll, { chord ('2', shift) }, true },
        { "pianoRoll.zoom3", TR_NOOP ("Zoom: sixteen bars"), Context::pianoRoll, { chord ('3', shift) }, true },
        { "pianoRoll.zoomAll", TR_NOOP ("Zoom to show everything"), Context::pianoRoll, { chord ('4', shift) }, true },
        { "pianoRoll.zoomSelection", TR_NOOP ("Zoom to the selection"), Context::pianoRoll, { chord ('5', shift) }, true },
        { "pianoRoll.previousView", TR_NOOP ("Previous view (before the zoom to the selection)"), Context::pianoRoll, {} }, // round 190qe
        { "pianoRoll.restoreSelection", TR_NOOP ("Restore selection"), Context::pianoRoll, {} },
        { "pianoRoll.centrePlayhead", TR_NOOP ("Center the view on the playhead"), Context::pianoRoll, { chord ('0', shift) }, true },
        // quick quantize (round 162, issue #9): FL's Ctrl+Q / Shift+Q, plus a 50% one to give a key of your own
        { "pianoRoll.quickQuantize", TR_NOOP ("Quick quantize (starts and lengths)"), Context::pianoRoll, { chord ('Q', ctrl) } },
        { "pianoRoll.quantizeStarts", TR_NOOP ("Quantize starts"), Context::pianoRoll, { chord ('Q', shift) }, true },
        { "pianoRoll.quantizeHalf", TR_NOOP ("Quantize starts 50% (halfway to the grid)"), Context::pianoRoll, {} },
        // FL's Edit › "Discard lengths" Shift+D (EEDiscLengthAction, ShortCut 8260; live check round 190tc: the selected
        // notes, all when none is selected, become notes of no length — FL's pills, core/NoLength.h). LYNX's own "Shrink to
        // grid" had Shift+D before: it stays, with no key (QUEUE-0.1.33 item 59, coordinator 11-30)
        { "pianoRoll.discardLengths", TR_NOOP ("Discard lengths"), Context::pianoRoll, { chord ('D', shift) } },
        { "pianoRoll.shrinkToGrid", TR_NOOP ("Shrink to grid"), Context::pianoRoll, {} },
        { "pianoRoll.follow", TR_NOOP ("Follow the playhead (auto scrolling) on/off"), Context::pianoRoll, {} },
        // FL's piano roll splitter (round 190fz, its hint "Right-click / shift+enter for alternate size"): the event
        // editor swaps with its alternate size (folded away by default) and back
        { "pianoRoll.eventPaneAlternate", TR_NOOP ("Event editor: alternate size"), Context::pianoRoll, { chord (enter, shift) } },
        // FL's Piano roll menu (round 168g, REA_rodada168g.md: the ShortcutsModule / EEMenu keys): View, Select, Stamp,
        // Edit and File items
        { "pianoRoll.gridHighlights", TR_NOOP ("Note grid highlights on/off"), Context::pianoRoll, { chord ('B', alt) } },
        { "pianoRoll.backgroundWave", TR_NOOP ("Background waveform on/off"), Context::pianoRoll, { chord ('N', alt) } },
        { "pianoRoll.showChordName", TR_NOOP ("Show chord name for selection on/off"), Context::pianoRoll, {} },
        { "pianoRoll.songBarsRuler", TR_NOOP ("Piano roll ruler: song bars on/off"), Context::pianoRoll, {} },
        // PR #384 (round 190up): the LYNX extra "Shift selects with the Draw tool too, and only adds"
        { "pianoRoll.shiftSelectsInDraw", TR_NOOP ("Piano roll: Shift selects with the Draw tool too, and only adds, on/off (LYNX)"), Context::pianoRoll, {} },
        { "pianoRoll.stackedLanes", TR_NOOP ("Piano roll: stacked controller lanes on/off (LYNX)"), Context::pianoRoll, {} }, // round 190on (P10)
        { "pianoRoll.selectRandomOne", TR_NOOP ("Select one at random"), Context::pianoRoll, { chord ('R', shift) }, true },
        { "pianoRoll.selectRandomMore", TR_NOOP ("Select more at random"), Context::pianoRoll, { chord ('M', shift) }, true },
        { "pianoRoll.selectOddSteps", TR_NOOP ("Select odd (swung) notes"), Context::pianoRoll, { chord ('O', shift) }, true },
        { "pianoRoll.stampNone", TR_NOOP ("Stamp: none (single notes)"), Context::pianoRoll, { chord ('N', shift) }, true },
        { "pianoRoll.insertSpace", TR_NOOP ("Insert space (the time selection)"), Context::pianoRoll, { chord (insert, ctrl) } },
        { "pianoRoll.sliceInsertSpace", TR_NOOP ("Slice & insert space"), Context::pianoRoll, { chord (insert, ctrl | alt) } },
        { "pianoRoll.deleteSpace", TR_NOOP ("Delete space (the time selection)"), Context::pianoRoll, { chord (del, ctrl) } },
        { "pianoRoll.trimSpace", TR_NOOP ("Trim to the time selection"), Context::pianoRoll, {} },
        { "pianoRoll.deleteAll", TR_NOOP ("Delete all the channel's notes"), Context::pianoRoll, {} },
        { "pianoRoll.insertControllerValue", TR_NOOP ("Insert current controller value"), Context::pianoRoll, { chord ('I', ctrl) } },
        { "pianoRoll.importMidi", TR_NOOP ("Import MIDI file..."), Context::pianoRoll, { chord ('M', ctrl) } },
        { "pianoRoll.exportMidi", TR_NOOP ("Export as MIDI file..."), Context::pianoRoll, { chord ('M', ctrl | shift) } },
        { "pianoRoll.pasteMidiClipboard", TR_NOOP ("Paste from MIDI clipboard..."), Context::pianoRoll, { chord ('V', ctrl | shift) } },
        { "pianoRoll.copyMidiClipboard", TR_NOOP ("Copy to MIDI clipboard"), Context::pianoRoll, {} },
        { "pianoRoll.openScore", TR_NOOP ("Open score..."), Context::pianoRoll, {} },
        { "pianoRoll.saveScore", TR_NOOP ("Save score as..."), Context::pianoRoll, {} },
        { "pianoRoll.browseScores", TR_NOOP ("Browse scores"), Context::pianoRoll, {} },
        // FL's Piano roll › Time markers: the same EEMarker* items as the Playlist's, on the pattern's markers (round 168g)
        { "pianoRoll.markerAdd", TR_NOOP ("Pattern time markers: Add one..."), Context::pianoRoll, { chord ('T', alt) } },
        { "pianoRoll.markerAuto", TR_NOOP ("Pattern time markers: Add auto"), Context::pianoRoll, { chord ('T', ctrl) } },
        { "pianoRoll.markerSignature", TR_NOOP ("Pattern time markers: Add time signature change..."), Context::pianoRoll, { chord ('T', shift | alt) } },
        // the tools and the other single letters (FL's keys; issue #12: they were fixed in the editor and won over a
        // global shortcut given the same key)
        { "pianoRoll.tool.pencil", TR_NOOP ("Tool: Draw"), Context::pianoRoll, { chord ('P') } },
        { "pianoRoll.tool.brush", TR_NOOP ("Tool: Paint"), Context::pianoRoll, { chord ('B') } },
        { "pianoRoll.tool.drumPaint", TR_NOOP ("Tool: Paint drum sequencer"), Context::pianoRoll, { chord ('N') } },
        { "pianoRoll.tool.eraser", TR_NOOP ("Tool: Delete"), Context::pianoRoll, { chord ('D') } },
        { "pianoRoll.tool.mute", TR_NOOP ("Tool: Mute"), Context::pianoRoll, { chord ('T') } },
        { "pianoRoll.tool.knife", TR_NOOP ("Tool: Slice"), Context::pianoRoll, { chord ('C') } },
        { "pianoRoll.tool.lasso", TR_NOOP ("Tool: Select"), Context::pianoRoll, { chord ('E') } },
        { "pianoRoll.tool.zoom", TR_NOOP ("Tool: Zoom"), Context::pianoRoll, { chord ('Z') } },
        { "pianoRoll.tool.listen", TR_NOOP ("Tool: Playback"), Context::pianoRoll, { chord ('Y') } },
        { "pianoRoll.slide", TR_NOOP ("Slide notes on/off (new notes)"), Context::pianoRoll, { chord ('S') } },
        // issue #523 (round 190zs-B): FL's Porta toggle beside Slide (FL 2026: key O toggles PortaBtn, S SlideBtn)
        { "pianoRoll.porta", TR_NOOP ("Porta notes on/off (new notes)"), Context::pianoRoll, { chord ('O') } },
        // round 190an (LYNX's own option; FL has none, so no key by default): the Piano roll's Snap to scale switch
        { "pianoRoll.scaleSnap", TR_NOOP ("Snap notes to the scale on/off"), Context::pianoRoll, {} },
        { "pianoRoll.previousChannel", TR_NOOP ("Previous channel"), Context::pianoRoll, { chord ('G') } },
        { "pianoRoll.nextChannel", TR_NOOP ("Next channel"), Context::pianoRoll, { chord ('K') } },
        { "pianoRoll.previousChannelWithNotes", TR_NOOP ("Previous channel with notes"), Context::pianoRoll, { chord ('H') } },
        { "pianoRoll.nextChannelWithNotes", TR_NOOP ("Next channel with notes"), Context::pianoRoll, { chord ('J') } },
        // issue #327 (round 190sj): the editing keys of the F1 sheet were fixed in the Piano roll's own key handler, so Manage
        // shortcuts had no entry for them (no "octave") and a remap could not reach them. FL 2026's ShortcutsModule has each
        // as an action of its own (EEShiftUAction / EEShiftDAction "Transpose up / down" Shift+Up/Down, EEShiftU12Action /
        // EEShiftD12Action "Transpose one octave up / down" Ctrl+Up/Down, EEShiftLAction / EEShiftRAction "Shift left /
        // right" Shift+Left/Right, EEMuteAction Alt+M, EEUnmuteAction Shift+Alt+M, EEDeselAction Ctrl+D; REA 167j). The plain
        // arrows (a LYNX extra since round 167j) are their second key.
        { "pianoRoll.selectAll", TR_NOOP ("Select all notes"), Context::pianoRoll, { chord ('A', ctrl) } },
        { "pianoRoll.copy", TR_NOOP ("Copy the selected notes"), Context::pianoRoll, { chord ('C', ctrl) } },
        { "pianoRoll.cut", TR_NOOP ("Cut the selected notes (all when none is selected)"), Context::pianoRoll, { chord ('X', ctrl) } },
        { "pianoRoll.paste", TR_NOOP ("Paste notes"), Context::pianoRoll, { chord ('V', ctrl) } },
        { "pianoRoll.duplicate", TR_NOOP ("Duplicate the selected notes (to the right)"), Context::pianoRoll, { chord ('B', ctrl) } },
        { "pianoRoll.portamento", TR_NOOP ("Portamento on/off (the selected notes)"), Context::pianoRoll, { chord ('P', ctrl) } },
        { "pianoRoll.deselect", TR_NOOP ("Deselect (notes and time)"), Context::pianoRoll, { chord ('D', ctrl) } },
        // round 190zp-c (K-consistency ea7f32): keys the Piano roll caught itself, in the key map now (FL's Del, Ctrl+G Glue,
        // Ctrl+L Legato, Ctrl+Shift+Left / Right rotate, Alt+V ghost notes, Ctrl+Alt+V editable ghosts, Ctrl+Alt+Home "Allow
        // resizing from left"), so Manage shortcuts lists them and the menus show their current keys
        { "pianoRoll.delete", TR_NOOP ("Delete the selected notes"), Context::pianoRoll, { chord (del) } },
        // round 190zp-c (C-palette 3a8b63, core/CustomActions.h): the user's Custom actions, no keys until one is bound
        { "custom.1", TR_NOOP ("Custom action 1"), Context::global, {} },
        { "custom.2", TR_NOOP ("Custom action 2"), Context::global, {} },
        { "custom.3", TR_NOOP ("Custom action 3"), Context::global, {} },
        { "custom.4", TR_NOOP ("Custom action 4"), Context::global, {} },
        { "custom.5", TR_NOOP ("Custom action 5"), Context::global, {} },
        { "custom.6", TR_NOOP ("Custom action 6"), Context::global, {} },
        { "custom.7", TR_NOOP ("Custom action 7"), Context::global, {} },
        { "custom.8", TR_NOOP ("Custom action 8"), Context::global, {} },
        { "custom.9", TR_NOOP ("Custom action 9"), Context::global, {} },
        { "pianoRoll.glue", TR_NOOP ("Join touching notes (the selected notes, all when none is selected)"), Context::pianoRoll, { chord ('G', ctrl) } },
        { "pianoRoll.legato", TR_NOOP ("Make legato (the selected notes, all when none is selected)"), Context::pianoRoll, { chord ('L', ctrl) } },
        { "pianoRoll.rotateLeft", TR_NOOP ("Rotate the notes left within the bar"), Context::pianoRoll, { chord (left, ctrl | shift) } },
        { "pianoRoll.rotateRight", TR_NOOP ("Rotate the notes right within the bar"), Context::pianoRoll, { chord (right, ctrl | shift) } },
        { "pianoRoll.ghostNotes", TR_NOOP ("Show ghost notes on/off"), Context::pianoRoll, { chord ('V', alt) } },
        { "pianoRoll.ghostEditable", TR_NOOP ("Ghost notes are editable on/off"), Context::pianoRoll, { chord ('V', ctrl | alt) } },
        { "pianoRoll.resizeFromLeft", TR_NOOP ("Allow resizing notes from the left on/off"), Context::pianoRoll, { chord (home, ctrl | alt) } },
        { "pianoRoll.muteNotes", TR_NOOP ("Mute the selected notes (all when none is selected)"), Context::pianoRoll, { chord ('M', alt) } },
        { "pianoRoll.unmuteNotes", TR_NOOP ("Unmute the selected notes (all when none is selected)"), Context::pianoRoll, { chord ('M', shift | alt) } },
        { "pianoRoll.transposeUp", TR_NOOP ("Transpose up (the selected notes, a semitone)"), Context::pianoRoll, { chord (up, shift) } },
        { "pianoRoll.transposeDown", TR_NOOP ("Transpose down (the selected notes, a semitone)"), Context::pianoRoll, { chord (down, shift) } },
        { "pianoRoll.octaveUp", TR_NOOP ("Transpose one octave up (the selected notes)"), Context::pianoRoll, { chord (up, ctrl) } },
        { "pianoRoll.octaveDown", TR_NOOP ("Transpose one octave down (the selected notes)"), Context::pianoRoll, { chord (down, ctrl) } },
        { "pianoRoll.shiftLeft", TR_NOOP ("Shift left (the selected notes, one grid step)"), Context::pianoRoll, { chord (left, shift) } },
        { "pianoRoll.shiftRight", TR_NOOP ("Shift right (the selected notes, one grid step)"), Context::pianoRoll, { chord (right, shift) } },
        // round 190tb (capture 190tb B3x / A9x, core/ArrowKeys.h): the arrows alone. FL 2026 scrolls the view with them (the
        // Piano roll three semitones up / down and a few pixels sideways, the Playlist a track up / down); the Clip-launch and
        // Simple layouts and the LYNX extra "Arrow keys move the selection without Shift" move the selection (the plain
        // arrows were the transpose / shift actions' second keys since round 167j)
        { "pianoRoll.arrowUp", TR_NOOP ("Up arrow: scroll up (FL), or transpose the selected notes up"), Context::pianoRoll, { chord (up) } },
        { "pianoRoll.arrowDown", TR_NOOP ("Down arrow: scroll down (FL), or transpose the selected notes down"), Context::pianoRoll, { chord (down) } },
        { "pianoRoll.arrowLeft", TR_NOOP ("Left arrow: scroll left (FL), or shift the selected notes left"), Context::pianoRoll, { chord (left) } },
        { "pianoRoll.arrowRight", TR_NOOP ("Right arrow: scroll right (FL), or shift the selected notes right"), Context::pianoRoll, { chord (right) } },

        // Playlist (focused)
        { "playlist.zoomIn", TR_NOOP ("Zoom in"), Context::playlist, { chord (pageUp) } },
        { "playlist.zoomOut", TR_NOOP ("Zoom out"), Context::playlist, { chord (pageDown) } },
        // round 190so (FL 2026 live check: with the typing keyboard off the plain 1-5 zoom the Playlist as Shift+1-5 do; with it
        // on they play notes or nothing, so the plain keys are not kept while the typing piano is on)
        { "playlist.zoom1", TR_NOOP ("Zoom: one bar"), Context::playlist, { chord ('1', shift), chord ('1') }, true },
        { "playlist.zoom2", TR_NOOP ("Zoom: four bars"), Context::playlist, { chord ('2', shift), chord ('2') }, true },
        { "playlist.zoom3", TR_NOOP ("Zoom: sixteen bars"), Context::playlist, { chord ('3', shift), chord ('3') }, true },
        { "playlist.zoomAll", TR_NOOP ("Zoom to show everything"), Context::playlist, { chord ('4', shift), chord ('4') }, true },
        { "playlist.zoomSelection", TR_NOOP ("Zoom to the selection"), Context::playlist, { chord ('5', shift), chord ('5') }, true },
        // round 190qe (D2-PL8, D2-PL9; LYNX's own, FL has neither, so no key by default: bind one in Manage shortcuts). Shift+5
        // again already goes back from a zoom to the selection
        { "playlist.previousView", TR_NOOP ("Previous view (before the zoom to the selection)"), Context::playlist, {} },
        { "playlist.restoreSelection", TR_NOOP ("Restore selection"), Context::playlist, {} },
        { "playlist.centrePlayhead", TR_NOOP ("Center the view on the playhead"), Context::playlist, { chord ('0', shift) }, true },
        { "playlist.rippleDelete", TR_NOOP ("Delete the selected clips and close the gaps"), Context::playlist, { chord (del, shift) } },
        { "playlist.ripple", TR_NOOP ("Ripple editing on/off"), Context::playlist, { chord ('S', shift) } },
        // FL's Playlist › Edit › "Automatic crossfades (current project)" (round 166e)
        { "playlist.autoCrossfades", TR_NOOP ("Automatic crossfades (current project) on/off"), Context::playlist, {} },
        // LYNX extra (round 190gz, issue #170): Playlist tracks linked to mixer tracks
        { "playlist.linkTracks", TR_NOOP ("Link Playlist tracks to mixer tracks: route track N to insert N (current project) on/off"), Context::playlist, {} },
        // LYNX extra (round 190ht, issue #154): the linked headers list their mixer track's insert effects
        { "playlist.trackInserts", TR_NOOP ("Show insert effects on linked tracks on/off"), Context::playlist, {} },
        // LYNX extra (round 190op, P4): hidden Playlist tracks
        { "playlist.showHiddenTracks", TR_NOOP ("Show hidden tracks on/off"), Context::playlist, {} },
        { "playlist.hideUnusedTracks", TR_NOOP ("Hide unused tracks"), Context::playlist, {} },
        // FL's legacy Pattern Blocks (round 170f, issue #60)
        { "playlist.patternBlocks", TR_NOOP ("Pattern blocks (current project) on/off"), Context::playlist, {} },
        { "playlist.automationLanes", TR_NOOP ("Automation lanes on/off"), Context::playlist, {} },
        // LYNX extra (round 190iu, issue #186): the wheel scrolls over the track headers and zooms over the arrangement
        { "playlist.wheelZones", TR_NOOP ("Wheel: scroll over the track headers, zoom over the arrangement on/off"), Context::playlist, {} },
        // LYNX extras (round 190st, issues #314 / #291): unbound, FL's keys stay FL's
        { "playlist.addStretchMarker", TR_NOOP ("Add a stretch marker at the mouse"), Context::playlist, {} },
        { "playlist.stretchLonger", TR_NOOP ("Stretch the selected audio clips one grid step longer"), Context::playlist, {} },
        { "playlist.stretchShorter", TR_NOOP ("Stretch the selected audio clips one grid step shorter"), Context::playlist, {} },
        { "playlist.stretchLongerFine", TR_NOOP ("Stretch the selected audio clips a tenth of a grid step longer"), Context::playlist, {} },
        { "playlist.stretchShorterFine", TR_NOOP ("Stretch the selected audio clips a tenth of a grid step shorter"), Context::playlist, {} },
        { "playlist.stretchFromPosition", TR_NOOP ("Stretch from the song position on/off"), Context::playlist, {} }, // (round 192e, #291)
        { "editing.tempTools", TR_NOOP ("Hold a tool key for a temporary tool on/off"), Context::playlist, {} },
        // LYNX extras (round 190jq: issues #191, #191.3, #164)
        { "playlist.pointerClick", TR_NOOP ("Pointer click (a click on an empty spot selects and moves the song position) on/off"), Context::playlist, {} },
        { "playlist.clipLanes", TR_NOOP ("Automation clips as lanes under their tracks on/off"), Context::playlist, {} },
        { "playlist.headerWidth", TR_NOOP ("Drag the track header column's right edge to widen it on/off"), Context::playlist, {} },
        { "playlist.midiDrop", TR_NOOP ("MIDI files dropped on the Playlist become pattern clips on/off"), Context::playlist, {} },
        { "playlist.clipsToLanes", TR_NOOP ("Move automation clips into their tracks' lanes"), Context::playlist, {} },
        // round 190qu (Discord 11-24): the way back, and Live / Bitwig's middle ground (no default keys: FL and Live have none)
        { "playlist.lanesToClips", TR_NOOP ("Turn automation lanes back into clips"), Context::playlist, {} },
        { "playlist.selectedClipsToLanes", TR_NOOP ("Move the selected automation clips into their tracks' lanes"), Context::playlist, {} },
        { "playlist.laneRangeToClip", TR_NOOP ("Make an automation clip from the time selection of the selected track's lanes"), Context::playlist, {} },
        { "layout.trackOnly", TR_NOOP ("Track-only mode on/off"), Context::playlist, {} },
        { "layout.convertTrackOnly", TR_NOOP ("Convert project to Track-only"), Context::playlist, {} }, // (round 190qu)
        // FL's Playlist menu › Picker panel › Enable (EEPatternsShowMenu; FL's shortcut page: Alt+P, issue #175)
        { "playlist.pickerPanel", TR_NOOP ("Picker panel on / off"), Context::playlist, { chord ('P', alt) } },
        { "playlist.blocksToClips", TR_NOOP ("Turn pattern blocks into clips"), Context::playlist, {} },
        // FL's Select › time (round 167k: EESelAroundSelAction, EESelPrevAction / EESelNextAction, Playlist focused)
        { "playlist.selectTimeAround", TR_NOOP ("Select time around selection"), Context::playlist, { chord (enter, ctrl) } },
        // comping (round 177c, Live's select + Enter; no key yet: Enter is FL's "Maximize or restore the Playlist")
        { "playlist.swipeSelectionToComp", TR_NOOP ("Send the time selection of the take lane to its comp"), Context::playlist, {} },
        { "playlist.timePrevious", TR_NOOP ("Select previous time"), Context::playlist, { chord (left, ctrl) } },
        { "playlist.timeNext", TR_NOOP ("Select next time"), Context::playlist, { chord (right, ctrl) } },
        // round 190on (research190oe P8, core/TransientNav.h): Pro Tools' Tab to transient, a LYNX extra. No default key in
        // any layout: Tab is FL's (Pattern), Shift+Tab Live's clip / device switch (Clip-launch), Alt+Left / Right the
        // Playlist's nudge (Simple's tracks are the Playlist's); the user picks keys in the Shortcut manager
        { "playlist.nextTransient", TR_NOOP ("Song position to the next transient of the selected audio clips"), Context::playlist, {} },
        { "playlist.prevTransient", TR_NOOP ("Song position to the previous transient of the selected audio clips"), Context::playlist, {} },
        { "playlist.extendToNextTransient", TR_NOOP ("Extend the time selection to the next transient"), Context::playlist, {} },
        { "playlist.extendToPrevTransient", TR_NOOP ("Extend the time selection to the previous transient"), Context::playlist, {} },
        { "audioEditor.nextTransient", TR_NOOP ("Audio editor / Clip View: cursor to the next transient"), Context::global, {} },
        { "audioEditor.prevTransient", TR_NOOP ("Audio editor / Clip View: cursor to the previous transient"), Context::global, {} },
        { "audioEditor.extendToNextTransient", TR_NOOP ("Audio editor / Clip View: extend the selection to the next transient"), Context::global, {} },
        { "audioEditor.extendToPrevTransient", TR_NOOP ("Audio editor / Clip View: extend the selection to the previous transient"), Context::global, {} },
        // round 190zg-b (ledger C-audioEditor 39ca92): the Audio editor's own keys, while it has the keyboard focus (its window,
        // an Edison slot's window or the Clip View's sample panel). FL Edison's keys where Edison has one: Edison_x64.dll's
        // WAVOptionsMenu items' ShortCut values and its buttons' hint keys (Delphi form data, read in round 190zg-b; e.g.
        // FadeInMenu 16454 = Ctrl+F, WRPasteMenu 32854 = Alt+V, ZoomOutFullMenu 36 = Home, RecBtn '^^R ^Record'). LYNX's
        // earlier keys stay where Edison has none (Backspace, Esc, E, F, +/-). Home / End are Edison's zoom keys, so the
        // cursor jumps have none. Undo / Redo stay the editor's own fixed keys (round 190zb's Edit menu work).
        { "audioEditor.open", TR_NOOP ("Open audio file..."), Context::audioEditor, { chord ('O', ctrl) } },
        { "audioEditor.saveAs", TR_NOOP ("Save as WAV"), Context::audioEditor, { chord ('S', ctrl) } },
        { "audioEditor.properties", TR_NOOP ("Edit properties..."), Context::audioEditor, { chord (f2) } },
        { "audioEditor.cut", TR_NOOP ("Cut"), Context::audioEditor, { chord ('X', ctrl) } },
        { "audioEditor.copy", TR_NOOP ("Copy"), Context::audioEditor, { chord ('C', ctrl) } },
        { "audioEditor.pasteInsert", TR_NOOP ("Paste insert"), Context::audioEditor, { chord ('V', ctrl) } },
        { "audioEditor.pasteReplace", TR_NOOP ("Paste replace"), Context::audioEditor, { chord ('V', alt) } },
        { "audioEditor.pasteMix", TR_NOOP ("Paste mix"), Context::audioEditor, { chord ('V', shift) } },
        { "audioEditor.pasteMixEnvelope", TR_NOOP ("Paste mix (envelope)"), Context::audioEditor, { chord ('V', ctrl | shift) } },
        { "audioEditor.pasteMixSpectral", TR_NOOP ("Paste mix (spectral)..."), Context::audioEditor, { chord ('V', ctrl | alt) } },
        { "audioEditor.pasteStretch", TR_NOOP ("Paste stretch"), Context::audioEditor, { chord ('T', ctrl | shift) } },
        { "audioEditor.pasteDrum", TR_NOOP ("Paste replace (drum)"), Context::audioEditor, { chord ('T', shift) } },
        { "audioEditor.delete", TR_NOOP ("Delete"), Context::audioEditor, { chord (del), chord (backspace) } },
        { "audioEditor.clear", TR_NOOP ("Clear (silence)"), Context::audioEditor, { chord (del, shift) } },
        { "audioEditor.trim", TR_NOOP ("Trim (keep the selection)"), Context::audioEditor, { chord (del, ctrl) } },
        { "audioEditor.deleteAfterLoop", TR_NOOP ("Delete the part after the loop"), Context::audioEditor, { chord (del, alt) } },
        { "audioEditor.insertSilence", TR_NOOP ("Insert silence..."), Context::audioEditor, { chord (insert) } },
        { "audioEditor.clickFree", TR_NOOP ("Click-free (smooth) editing"), Context::audioEditor, { chord ('C') } },
        { "audioEditor.selectAll", TR_NOOP ("Select all"), Context::audioEditor, {} }, // (Edison's Ctrl+A selects the zoomed part)
        { "audioEditor.selectZoomed", TR_NOOP ("Select zoomed part"), Context::audioEditor, { chord ('A', ctrl) } },
        { "audioEditor.deselect", TR_NOOP ("Deselect"), Context::audioEditor, { chord (up), chord (escape) } },
        { "audioEditor.selectPreviousRegion", TR_NOOP ("Select previous region"), Context::audioEditor, { chord (left) } },
        { "audioEditor.selectNextRegion", TR_NOOP ("Select next region"), Context::audioEditor, { chord (right) } },
        { "audioEditor.cancelEnvelopes", TR_NOOP ("Cancel all envelopes"), Context::audioEditor, { chord ('E', alt) } },
        { "audioEditor.addPoints", TR_NOOP ("Add points at selection"), Context::audioEditor, { chord ('P') } },
        { "audioEditor.mixdownEnvelopes", TR_NOOP ("Mixdown amp envelopes"), Context::audioEditor, { chord ('E', ctrl) } },
        { "audioEditor.amp", TR_NOOP ("Amp..."), Context::audioEditor, { chord ('A', alt) } },
        { "audioEditor.normalize", TR_NOOP ("Normalize"), Context::audioEditor, { chord ('N', ctrl) } },
        { "audioEditor.fadeIn", TR_NOOP ("Fade in"), Context::audioEditor, { chord ('F', ctrl) } },
        { "audioEditor.fadeOut", TR_NOOP ("Fade out"), Context::audioEditor, { chord ('F', alt) } },
        { "audioEditor.reverse", TR_NOOP ("Reverse"), Context::audioEditor, { chord (left, alt) } },
        { "audioEditor.stretch", TR_NOOP ("Time stretch / pitch shift..."), Context::audioEditor, { chord ('T', alt) } },
        { "audioEditor.drumStretch", TR_NOOP ("Drum(loop) stretch..."), Context::audioEditor, { chord ('T', ctrl) } },
        { "audioEditor.claw", TR_NOOP ("Claw machine..."), Context::audioEditor, { chord ('W', alt) } },
        { "audioEditor.acquireThreshold", TR_NOOP ("Acquire noise threshold"), Context::audioEditor, { chord ('N', alt) } },
        { "audioEditor.reverb", TR_NOOP ("Convolution reverb..."), Context::audioEditor, { chord ('R', ctrl) } },
        { "audioEditor.blur", TR_NOOP ("Blur..."), Context::audioEditor, { chord ('B', ctrl) } },
        { "audioEditor.equalize", TR_NOOP ("Equalize..."), Context::audioEditor, { chord ('Q', ctrl) } },
        { "audioEditor.acquireNoiseProfile", TR_NOOP ("Acquire noise profile"), Context::audioEditor, { chord ('U', alt) } },
        { "audioEditor.denoise", TR_NOOP ("Clean up (denoise)..."), Context::audioEditor, { chord ('U', ctrl) } },
        { "audioEditor.matchSpectrum", TR_NOOP ("Match spectrum..."), Context::audioEditor, { chord ('M', ctrl) } },
        { "audioEditor.tuneLoop", TR_NOOP ("Tune loop..."), Context::audioEditor, { chord ('L', ctrl) } },
        { "audioEditor.addMarker", TR_NOOP ("Add marker"), Context::audioEditor, { chord ('M') } },
        { "audioEditor.addRegion", TR_NOOP ("Add region"), Context::audioEditor, { chord ('M', alt) } },
        { "audioEditor.setLoop", TR_NOOP ("Set loop"), Context::audioEditor, { chord ('L', alt) } },
        { "audioEditor.deleteMarkers", TR_NOOP ("Delete markers in the selection"), Context::audioEditor, { chord (del, ctrl | shift) } },
        { "audioEditor.renameAll", TR_NOOP ("Rename all..."), Context::audioEditor, { chord (f2, ctrl) } },
        { "audioEditor.autoSlice", TR_NOOP ("Medium auto-slicing"), Context::audioEditor, { chord ('S', alt) } },
        { "audioEditor.spectrum", TR_NOOP ("Spectrogram"), Context::audioEditor, { chord ('S') } },
        { "audioEditor.zoomIn", TR_NOOP ("Zoom in"), Context::audioEditor, { chord (pageUp), chord ('=', shift), chord ('='), chord (numpadPlus) } },
        { "audioEditor.zoomOut", TR_NOOP ("Zoom out"), Context::audioEditor, { chord (pageDown), chord ('-'), chord (numpadMinus) } },
        { "audioEditor.zoomOutFull", TR_NOOP ("Zoom out full"), Context::audioEditor, { chord (home), chord ('F') } },
        { "audioEditor.zoomSelection", TR_NOOP ("Zoom on the selection"), Context::audioEditor, { chord (end) } },
        { "audioEditor.zoomLeft", TR_NOOP ("Zoom on left of selection"), Context::audioEditor, { chord (left, ctrl) } },
        { "audioEditor.zoomRight", TR_NOOP ("Zoom on right of selection"), Context::audioEditor, { chord (right, ctrl) } },
        { "audioEditor.snapGrid", TR_NOOP ("Snap to grid"), Context::audioEditor, { chord ('1') } },
        { "audioEditor.snapRegions", TR_NOOP ("Snap to regions"), Context::audioEditor, { chord ('2') } },
        { "audioEditor.snapSamples", TR_NOOP ("Snap to samples"), Context::audioEditor, { chord ('3') } },
        { "audioEditor.snapZeroCrossing", TR_NOOP ("Snap to zero-crossing"), Context::audioEditor, { chord ('4') } },
        { "audioEditor.snapPitchPeriod", TR_NOOP ("Snap to pitch period"), Context::audioEditor, { chord ('5') } },
        { "audioEditor.playStop", TR_NOOP ("Play / stop"), Context::audioEditor, { chord (space) } },
        { "audioEditor.record", TR_NOOP ("Record"), Context::audioEditor, { chord ('R') } },
        { "audioEditor.loop", TR_NOOP ("Loop"), Context::audioEditor, { chord ('L') } },
        { "audioEditor.follow", TR_NOOP ("Follow"), Context::audioEditor, { chord ('A') } },
        { "audioEditor.slave", TR_NOOP ("Slave playback to host"), Context::audioEditor, { chord ('H') } },
        { "audioEditor.muteInput", TR_NOOP ("Mute input"), Context::audioEditor, { chord ('I') } },
        { "audioEditor.nextEnvelope", TR_NOOP ("Edit the next envelope (wave, volume, panning, stereo separation)"), Context::audioEditor, { chord ('E') } },
        { "audioEditor.cursorStart", TR_NOOP ("Cursor to the start"), Context::audioEditor, {} },
        { "audioEditor.cursorEnd", TR_NOOP ("Cursor to the end"), Context::audioEditor, {} },
        // round 190zg-b (ledger C-tracker 0ab5c1): the Tracker's command keys (the ones its legend and menus name). Moving
        // the cursor (arrows, Page Up / Down, Home / End, Shift to select) and typing notes / values stay its own keys.
        { "tracker.edit", TR_NOOP ("Edit mode on / off (the typing keys write notes at the cursor)"), Context::tracker, { chord ('E', ctrl) } },
        { "tracker.octaveUp", TR_NOOP ("Octave up"), Context::tracker, { chord (numpadMultiply) } },
        { "tracker.octaveDown", TR_NOOP ("Octave down"), Context::tracker, { chord (numpadDivide) } },
        { "tracker.editStepUp", TR_NOOP ("Edit step up"), Context::tracker, { chord (numpadMultiply, ctrl) } },
        { "tracker.editStepDown", TR_NOOP ("Edit step down"), Context::tracker, { chord (numpadDivide, ctrl) } },
        { "tracker.transposeUp", TR_NOOP ("Transpose up"), Context::tracker, { chord (up, ctrl) } },
        { "tracker.transposeDown", TR_NOOP ("Transpose down"), Context::tracker, { chord (down, ctrl) } },
        { "tracker.transposeOctaveUp", TR_NOOP ("Transpose up an octave"), Context::tracker, { chord (up, ctrl | shift) } },
        { "tracker.transposeOctaveDown", TR_NOOP ("Transpose down an octave"), Context::tracker, { chord (down, ctrl | shift) } },
        { "tracker.addColumn", TR_NOOP ("Add a note column"), Context::tracker, { chord (right, alt) } },
        { "tracker.removeColumn", TR_NOOP ("Remove a note column"), Context::tracker, { chord (left, alt) } },
        { "tracker.nextTrack", TR_NOOP ("Next track"), Context::tracker, { chord (tab) } },
        { "tracker.previousTrack", TR_NOOP ("Previous track"), Context::tracker, { chord (tab, shift) } },
        { "tracker.selectAll", TR_NOOP ("Select all"), Context::tracker, { chord ('A', ctrl) } },
        { "tracker.copy", TR_NOOP ("Copy"), Context::tracker, { chord ('C', ctrl) } },
        { "tracker.cut", TR_NOOP ("Cut"), Context::tracker, { chord ('X', ctrl) } },
        { "tracker.paste", TR_NOOP ("Paste"), Context::tracker, { chord ('V', ctrl) } },
        { "tracker.interpolate", TR_NOOP ("Interpolate the volumes of the selection"), Context::tracker, { chord ('I', ctrl) } },
        { "tracker.clear", TR_NOOP ("Clear"), Context::tracker, { chord (del) } },
        { "tracker.insertRow", TR_NOOP ("Insert a row"), Context::tracker, { chord (insert) } },
        { "tracker.deleteRow", TR_NOOP ("Delete the row above"), Context::tracker, { chord (backspace) } },
        // FL 2026's Playlist › Time markers (round 167k: EEMarkerAdd2Menu 32852, EEMarkerAddAutoMenu 16468,
        // EEMarkerAddTSChangeMenu 41044, EEMarkerAddSongLoopMenu 8276); Ctrl+T stays the typing piano elsewhere
        { "playlist.markerAdd", TR_NOOP ("Time markers: Add one..."), Context::playlist, { chord ('T', alt) } },
        { "playlist.markerAuto", TR_NOOP ("Time markers: Add auto"), Context::playlist, { chord ('T', ctrl) } },
        { "playlist.markerSignature", TR_NOOP ("Time markers: Add time signature change..."), Context::playlist, { chord ('T', shift | alt) } },
        { "playlist.markerLoop", TR_NOOP ("Time markers: Place loop"), Context::playlist, { chord ('T', shift) } },
        // FL 2026's Playlist › Edit (round 167k: EEPitchSelectedAudioClipsDown/UpAction, EEReverseSelectedAudioClipsAction)
        // round 190so (FL 2026 live check + REA FUN_00e52360 / FUN_00e2d7b0): FL's Playlist takes 7 / 8 / 9 with any modifier and
        // before the typing keyboard; Ctrl makes the pitch "incremental" (the 1st selected audio clip moves 1 semitone, the
        // 2nd 2, ...). Alt+7 / 8 / 9 stay FL's recent projects (global).
        { "playlist.pitchClipsDown", TR_NOOP ("Pitch selected audio clips one semitone down"), Context::playlist, { chord ('7'), chord ('7', shift) }, true, true },
        { "playlist.pitchClipsUp", TR_NOOP ("Pitch selected audio clips one semitone up"), Context::playlist, { chord ('8'), chord ('8', shift) }, true, true },
        { "playlist.reverseClips", TR_NOOP ("Reverse selected audio clips"), Context::playlist,
          { chord ('9'), chord ('9', shift), chord ('9', ctrl), chord ('9', ctrl | shift), chord ('9', ctrl | alt) }, true, true },
        { "playlist.pitchClipsDownIncremental", TR_NOOP ("Pitch selected audio clips down, one semitone more for each (incremental)"), Context::playlist,
          { chord ('7', ctrl), chord ('7', ctrl | shift), chord ('7', ctrl | alt) } },
        { "playlist.pitchClipsUpIncremental", TR_NOOP ("Pitch selected audio clips up, one semitone more for each (incremental)"), Context::playlist,
          { chord ('8', ctrl), chord ('8', ctrl | shift), chord ('8', ctrl | alt) } },
        { "playlist.quantizeStarts", TR_NOOP ("Quantize the clips' starts"), Context::playlist, { chord ('Q', ctrl) } },
        { "playlist.quantizeHalf", TR_NOOP ("Quantize the clips' starts 50% (halfway to the grid)"), Context::playlist, {} },
        { "playlist.follow", TR_NOOP ("Follow the playhead (auto scrolling) on/off"), Context::playlist, {} },
        { "playlist.tool.pencil", TR_NOOP ("Tool: Draw"), Context::playlist, { chord ('P') } },
        { "playlist.tool.brush", TR_NOOP ("Tool: Paint"), Context::playlist, { chord ('B') } },
        { "playlist.tool.eraser", TR_NOOP ("Tool: Delete"), Context::playlist, { chord ('D') } },
        { "playlist.tool.mute", TR_NOOP ("Tool: Mute"), Context::playlist, { chord ('T') } },
        { "playlist.tool.knife", TR_NOOP ("Tool: Slice"), Context::playlist, { chord ('C') } },
        { "playlist.tool.lasso", TR_NOOP ("Tool: Select"), Context::playlist, { chord ('E') } },
        { "playlist.tool.zoom", TR_NOOP ("Tool: Zoom"), Context::playlist, { chord ('Z') } },
        { "playlist.tool.listen", TR_NOOP ("Tool: Playback"), Context::playlist, { chord ('Y') } },
        { "playlist.tool.slip", TR_NOOP ("Tool: Slip"), Context::playlist, { chord ('S') } },
        // issue #219 (round 190ng): FL's snap key (the main snap's hint "BkSp: Main snap", REA r168s f05), now in the key
        // map; "snap.toggle" is the same from any window, without a key until one is given (e.g. Alt+S)
        { "playlist.snapToggle", TR_NOOP ("Snap on/off (the main snap)"), Context::playlist, { chord (backspace) } },
        { "playlist.changeIcon", TR_NOOP ("Change the selected tracks' icon"), Context::playlist, { chord (f3) } },
        // issue #563 (round 193b): FL has it in the track's menu only (F2 there renames the pattern), so no key of its own
        { "playlist.renameTrack", TR_NOOP ("Rename, color and icon of the selected Playlist track"), Context::playlist, {} },
        { "pianoRoll.snapToggle", TR_NOOP ("Snap on/off (the main snap)"), Context::pianoRoll, { chord (backspace) } },
        { "snap.toggle", TR_NOOP ("Snap on/off, from any window (the main snap)"), Context::global, {} },
        // FL's Performance mode (round 165m; Ctrl+P on FL's Playlist menu [DFM])
        { "playlist.performanceMode", TR_NOOP ("Performance mode on/off (launch the clips before the Start marker)"), Context::playlist, { chord ('P', ctrl) } },
        { "playlist.zoomPerformance", TR_NOOP ("Zoom on the performance clips"), Context::playlist, { chord ('6', shift) }, true },
        { "playlist.perfClipProgress", TR_NOOP ("Show the performance clips' progress"), Context::playlist, {} },
        { "playlist.perfTrackProgress", TR_NOOP ("Show the performance tracks' progress"), Context::playlist, {} },
        // round 168f: FL's Playlist keys and menu items ([DFM ShortcutsModule] EEMergeAction Ctrl+G, EEClonePLTracksAction
        // Ctrl+Shift+B, EEMakeUniqueAction Ctrl+Shift+V; the STRETCH button's hint "Shift+M")
        { "playlist.mergePatternClips", TR_NOOP ("Merge pattern clips"), Context::playlist, { chord ('G', ctrl) } },
        // round 180c: [DFM ShortcutsModule] EEMergeSimAction Ctrl+Shift+G, EEMergeAutoClipsAction Ctrl+Alt+G
        { "playlist.mergeSimilarClips", TR_NOOP ("Merge similar pattern clips"), Context::playlist, { chord ('G', ctrl | shift) } },
        { "playlist.mergeAutomationClips", TR_NOOP ("Merge automation clips"), Context::playlist, { chord ('G', ctrl | alt) } },
        { "playlist.cloneTracks", TR_NOOP ("Clone selected playlist track(s)"), Context::playlist, { chord ('B', ctrl | shift) } },
        // issue #573 (round 193b2, LYNX extra): Ctrl+L does nothing in FL's Playlist (its Channel rack, Mixer and Piano roll have
        // their own; [DFM ShortcutsModule] EEQuickLegatoAction is in the Piano roll's list of tools, not in the Playlist's)
        { "playlist.linkEmptyTracks", TR_NOOP ("Give the selected empty tracks their mixer tracks"), Context::playlist, { chord ('L', ctrl) } },
        // issue #249 (round 190qo): no key in FL (a track is muted with its LED, soloed with a right-click or Ctrl+click on it);
        // free for the user to bind in the Shortcut manager
        { "playlist.muteTracks", TR_NOOP ("Mute / unmute the selected playlist track(s)"), Context::playlist, {} },
        { "playlist.soloTrack", TR_NOOP ("Solo / unsolo the selected playlist track"), Context::playlist, {} },
        // round 190zp-c (K-consistency ea7f32): keys the Playlist caught itself (FL's Ctrl+Ins / Ctrl+Del / Del)
        { "playlist.insertSpace", TR_NOOP ("Insert space (the time selection's length, across all tracks)"), Context::playlist, { chord (insert, ctrl) } },
        { "playlist.deleteSpace", TR_NOOP ("Delete space (the time selection, across all tracks)"), Context::playlist, { chord (del, ctrl) } },
        { "playlist.delete", TR_NOOP ("Delete the selected clips"), Context::playlist, { chord (del) } },
        { "playlist.makeUnique", TR_NOOP ("Make the selected clips unique"), Context::playlist, { chord ('V', ctrl | shift) } },
        // FL's Alt+M / Shift+Alt+M (EEMuteAction / EEUnmuteAction, issue #53): the selected clips, or all of them
        { "playlist.muteClips", TR_NOOP ("Mute the selected clips (all when none is selected)"), Context::playlist, { chord ('M', alt) } },
        { "playlist.unmuteClips", TR_NOOP ("Unmute the selected clips (all when none is selected)"), Context::playlist, { chord ('M', shift | alt) } },
        { "playlist.stretchMode", TR_NOOP ("Stretch audio when resizing audio clips on/off"), Context::playlist, { chord ('M', shift) } },
        { "playlist.createVariants", TR_NOOP ("Create variants when stretching audio clips on/off"), Context::playlist, {} },
        { "playlist.lockAllToContent", TR_NOOP ("Lock all playlist tracks to content"), Context::playlist, {} },
        { "playlist.unlockAllFromContent", TR_NOOP ("Unlock all playlist tracks from content"), Context::playlist, {} },
        { "playlist.resetEmptyTracks", TR_NOOP ("Reset empty playlist tracks"), Context::playlist, {} },
        { "playlist.collapseAllGroups", TR_NOOP ("Collapse all grouped tracks"), Context::playlist, {} },
        { "playlist.expandAllGroups", TR_NOOP ("Expand all grouped tracks"), Context::playlist, {} },
        { "playlist.purgeUnusedAudio", TR_NOOP ("Purge unused audio clips"), Context::playlist, {} },
        // round 189e: FL's Playlist Edit / Select items it lacked (EEMenu as the Playlist enables it, FL 2026 shots f04/f06)
        { "playlist.shiftLeft", TR_NOOP ("Shift the selected clips left (one snap step)"), Context::playlist, { chord (left, shift) } },
        { "playlist.shiftRight", TR_NOOP ("Shift the selected clips right (one snap step)"), Context::playlist, { chord (right, shift) } },
        { "playlist.shiftUp", TR_NOOP ("Shift the selected clips up (one track)"), Context::playlist, { chord (up, shift) } },
        { "playlist.shiftDown", TR_NOOP ("Shift the selected clips down (one track)"), Context::playlist, { chord (down, shift) } },
        // issue #365 (round 190tp, LYNX's own): the selected tracks one place up / down, as the track menu's Move up / down. FL
        // 2026 has no key for it (Shift+wheel over the headers only) and leaves Alt+Up / Down unused in its Playlist (live
        // check, docs/analise/REA_rodada190tp.md); FL's Channel rack moves channels with the same keys
        { "playlist.moveTrackUp", TR_NOOP ("Move the selected tracks up"), Context::playlist, { chord (up, alt) } },
        { "playlist.moveTrackDown", TR_NOOP ("Move the selected tracks down"), Context::playlist, { chord (down, alt) } },
        { "playlist.arrowUp", TR_NOOP ("Up arrow: scroll up a track (FL)"), Context::playlist, { chord (up) } }, // (round 190tb)
        { "playlist.arrowDown", TR_NOOP ("Down arrow: scroll down a track (FL)"), Context::playlist, { chord (down) } },
        // round 190ag (issue #147): FL's editor KeyDown (FUN_00e52360) sends Left / Right with Alt held, with or without
        // Shift, to the same shift as Shift+Left / Right (FUN_00e51730), which then steps by a pixel's worth of ticks
        { "playlist.nudgeLeft", TR_NOOP ("Nudge the selected clips left (fine step, no snap)"), Context::playlist, { chord (left, alt), chord (left, alt | shift) } },
        { "playlist.nudgeRight", TR_NOOP ("Nudge the selected clips right (fine step, no snap)"), Context::playlist, { chord (right, alt), chord (right, alt | shift) } },
        { "playlist.sliceInsertSpace", TR_NOOP ("Slice & insert space"), Context::playlist, { chord (insert, ctrl | alt) } },
        // FL 2026's Insert in the Playlist (its shortcut list: "Slice Clip at cursor position"; live check round 190tp)
        { "playlist.sliceAtMouse", TR_NOOP ("Slice the clip under the mouse (at the nearest grid line)"), Context::playlist, { chord (insert) } },
        { "playlist.trimSpace", TR_NOOP ("Trim selection (keep only the time selection)"), Context::playlist, {} },
        // issue #285 (round 190rc, LYNX extra): FL slices with the Slice tool only (no command, no key); Live's Split is
        // Ctrl+E in the Clip-launch layout. No default key, so FL's list stays as it is
        { "playlist.splitAtPlayhead", TR_NOOP ("Cut clips at the song position (the selected ones, else every clip there)"), Context::playlist, {} },
        // issue #424 (round 190xm, LYNX's own: FL has the gain handle's menu only): its Type in value... and Reset gain as actions
        // on the selected audio clips; no default keys
        { "playlist.clipGainSet", TR_NOOP ("Set clip gain... (the selected audio clips: type a value in dB)"), Context::playlist, {} },
        { "playlist.clipGainReset", TR_NOOP ("Reset clip gain (the selected audio clips back to 0 dB)"), Context::playlist, {} },
        // round 190cg: Live's arrangement commands on the time selection (no default keys: FL's stay as they are)
        { "playlist.loopSwitch", TR_NOOP ("Loop the time selection on/off (the range stays)"), Context::playlist, {} },
        { "playlist.loopHalve", TR_NOOP ("Halve the time selection"), Context::playlist, {} },
        { "playlist.loopDouble", TR_NOOP ("Double the time selection"), Context::playlist, {} },
        { "playlist.duplicateTime", TR_NOOP ("Duplicate time"), Context::playlist, {} },
        // round 190ne (core/TrackClips.h): Bitwig's "Duplicate as Alias" (Ctrl+Alt+D) on FL's Duplicate key
        { "playlist.duplicateLinked", TR_NOOP ("Duplicate the selected clips as linked copies (track clips share their notes)"), Context::playlist, { chord ('B', ctrl | alt) } },
        { "playlist.cutTime", TR_NOOP ("Cut time"), Context::playlist, {} },
        { "playlist.copyTime", TR_NOOP ("Copy time"), Context::playlist, {} },
        { "playlist.pasteTime", TR_NOOP ("Paste time"), Context::playlist, {} },
        { "playlist.cropClips", TR_NOOP ("Crop the selected clips to the time selection"), Context::playlist, {} },
        { "playlist.automationFollowsClips", TR_NOOP ("Automation follows clips on/off"), Context::playlist, {} },
        { "playlist.deselect", TR_NOOP ("Deselect (clips and time)"), Context::playlist, { chord ('D', ctrl) } },
        // issue #327 (round 190sj): the Playlist's editing keys of the F1 sheet, fixed in its key handler before (FL's keys:
        // the FL manual's shortcut list, Playlist and Piano roll: Ctrl+A select all, Ctrl+C / X / V, Ctrl+B duplicate to the right)
        { "playlist.selectAll", TR_NOOP ("Select all (clips and time)"), Context::playlist, { chord ('A', ctrl) } },
        { "playlist.copy", TR_NOOP ("Copy the selected clips"), Context::playlist, { chord ('C', ctrl) } },
        { "playlist.cut", TR_NOOP ("Cut the selected clips"), Context::playlist, { chord ('X', ctrl) } },
        { "playlist.paste", TR_NOOP ("Paste clips"), Context::playlist, { chord ('V', ctrl) } },
        { "playlist.duplicate", TR_NOOP ("Duplicate the selected clips (to the right)"), Context::playlist, { chord ('B', ctrl) } },
        { "playlist.selectBySource", TR_NOOP ("Select by selected source"), Context::playlist, { chord ('C', shift) } },
        { "playlist.invertSelection", TR_NOOP ("Invert selection"), Context::playlist, { chord ('I', shift) } },
        // round 189g: FL's Edit / Select options ([DFM ShortcutsModule] EEMakeUniqueAsSampleAction, EELeftResizingAction
        // ShortCut 49188 = Ctrl+Alt+Home, EEShiftMouseWheelNudgeAction, EECreateNewClipsWithManualFadesAction,
        // EESnapFadeHandlesAction, EESelMagicAction)
        { "playlist.makeUniqueAsSample", TR_NOOP ("Make the selected audio clips unique as samples"), Context::playlist, {} },
        { "playlist.toStart", TR_NOOP ("Move the playback marker to start"), Context::playlist, { chord (home) } }, // (issue #195)
        { "playlist.leftResizing", TR_NOOP ("Allow resizing clips from the left on/off"), Context::playlist, { chord (home, ctrl | alt) } },
        { "playlist.wheelNudging", TR_NOOP ("Nudge clips with Shift+mouse wheel on/off"), Context::playlist, {} },
        { "playlist.manualFades", TR_NOOP ("Create new clips with manual fades on/off"), Context::playlist, {} },
        { "playlist.snapFadeHandles", TR_NOOP ("Snap fade handles on/off"), Context::playlist, {} },
        { "playlist.magicLasso", TR_NOOP ("Magic lasso (circle clips with the mouse to select them) on/off"), Context::playlist, {} },

        // Browser (focused)
        { "browser.previous", TR_NOOP ("Previous file (preview)"), Context::browser, { chord (up) } },
        { "browser.next", TR_NOOP ("Next file (preview)"), Context::browser, { chord (down) } },
        { "browser.swapPrevious", TR_NOOP ("Previous file into the selected channel"), Context::browser, { chord (up, shift) } },
        { "browser.swapNext", TR_NOOP ("Next file into the selected channel"), Context::browser, { chord (down, shift) } },
        { "browser.load", TR_NOOP ("Load the file into the selected channel"), Context::browser, { chord (enter) } },
        // round 190ld (DL-98): Live's Shift+Enter preview; it acts in the Clip-launch layout only
        { "browser.previewLive", TR_NOOP ("Preview the selected file (Clip-launch layout)"), Context::browser, { chord (enter, shift) } },
        { "browser.closeFolder", TR_NOOP ("Close the folder (or go to the parent folder)"), Context::browser, { chord (left) } },
        { "browser.openFolder", TR_NOOP ("Open the folder"), Context::browser, { chord (right) } },
        // round 190ta (FL 2026 live check 11-30, rea033_190ta raw/fl-browser-options-menu.png: the Browser's F2 is "Find
        // previous"): renaming a plugin keeps its action, unbound (FL gives it no key); the coordinator's decision 11-30
        { "browser.rename", TR_NOOP ("Rename the selected plugin (Plugin database)"), Context::browser, {} },
        // round 190lr (DF-97): FL's "Use (F3) to skip to the next matching item" of a search (Shift+F3: the previous one)
        { "browser.findNext", TR_NOOP ("Next search match"), Context::browser, { chord (f3) } },
        { "browser.findPrevious", TR_NOOP ("Previous search match"), Context::browser, { chord (f2), chord (f3, shift) } }, // (F2: FL's, round 190ta)
        // round 190lr (DF-96 FL's navigation history; DL-102 Live's Ctrl+[ / Ctrl+])
        { "browser.historyBack", TR_NOOP ("Previous location"), Context::browser, { chord (backspace), chord ('[', ctrl) } },
        { "browser.historyForward", TR_NOOP ("Next location"), Context::browser, { chord (backspace, shift), chord (']', ctrl) } },
        // round 190ta (the 0.1.33 REA gap-hunt): FL's Browser collapse button, hint "Ctrl+Up Collapse structure" (SBCollapseBtn)
        { "browser.collapseAll", TR_NOOP ("Collapse structure (close every folder)"), Context::browser, { chord (up, ctrl) } },
        // issue #440 (round 190xm): FL's Browser menu "Reread structure", Ctrl+R (REA_rodada165z-a 9.1); Shift+F5 as asked
        { "browser.reread", TR_NOOP ("Reread structure (list the open folders again)"), Context::browser, { chord ('R', ctrl), chord (f5, shift) } },
        // issue #366 (round 190tp, LYNX's own; FL 2026's Browser pastes nothing): files copied in the file manager are copied
        // into the selected folder, as a drop there; with nothing such on the clipboard Ctrl+V does what it did before
        { "browser.paste", TR_NOOP ("Paste files copied in the file manager into the selected folder"), Context::browser, { chord ('V', ctrl) } },
        // Round 190ce: the Browser's collections with the reference DAW's keys (1-7 put the selected item into a colour
        // collection or take it out, 0 takes it out of all; docs/analise/REA_rodada190ce.md §1). Plain keys: the typing
        // keyboard keeps them while it is on.
        { "browser.collection1", TR_NOOP ("Collection 1 (Starred): add or remove the selected item"), Context::browser, { chord ('1') } },
        { "browser.collection2", TR_NOOP ("Collection 2: add or remove the selected item"), Context::browser, { chord ('2') } },
        { "browser.collection3", TR_NOOP ("Collection 3: add or remove the selected item"), Context::browser, { chord ('3') } },
        { "browser.collection4", TR_NOOP ("Collection 4: add or remove the selected item"), Context::browser, { chord ('4') } },
        { "browser.collection5", TR_NOOP ("Collection 5: add or remove the selected item"), Context::browser, { chord ('5') } },
        { "browser.collection6", TR_NOOP ("Collection 6: add or remove the selected item"), Context::browser, { chord ('6') } },
        { "browser.collection7", TR_NOOP ("Collection 7: add or remove the selected item"), Context::browser, { chord ('7') } },
        { "browser.clearCollections", TR_NOOP ("Remove the selected item from every collection"), Context::browser, { chord ('0') } },

        // Mixer (focused)
        { "mixer.moveLeft", TR_NOOP ("Move the selected inserts left"), Context::mixer, { chord (left, alt) } },
        { "mixer.moveRight", TR_NOOP ("Move the selected inserts right"), Context::mixer, { chord (right, alt) } },
        // #225 (round 190nq): FL 2026 selects the previous / next mixer track with Left / Right, and with Ctrl or Shift held
        // too (checked in FL, [SHOT] 190nq mixkeys); Alt moves the tracks (above)
        { "mixer.selectPrevious", TR_NOOP ("Select the previous mixer track"), Context::mixer, { chord (left), chord (left, ctrl), chord (left, shift) } },
        { "mixer.selectNext", TR_NOOP ("Select the next mixer track"), Context::mixer, { chord (right), chord (right, ctrl), chord (right, shift) } },
        { "mixer.linkChannels", TR_NOOP ("Route selected channels to this track"), Context::mixer, { chord ('L', ctrl) } },
        { "mixer.linkChannelsFrom", TR_NOOP ("Route selected channels starting from this track"), Context::mixer, { chord ('L', ctrl | shift) } },
        { "mixer.selectLinkedChannels", TR_NOOP ("Select the channels linked to the selected insert"), Context::mixer, { chord ('L', alt) } },
        { "mixer.waveforms", TR_NOOP ("Waveforms instead of the peak meters"), Context::mixer, { chord ('W', alt) } }, // round 190lr (DF-60)
        // FL's mixer track menu keys (round 167k, the DFM's ShortCut values: F2, S, Alt+R, Shift+Alt+R)
        { "mixer.rename", TR_NOOP ("Rename, color and icon of the selected mixer track"), Context::mixer, { chord (f2) } },
        { "mixer.changeIcon", TR_NOOP ("Change the selected mixer track's icon"), Context::mixer, { chord (f3) } },
        { "mixer.audioEditor", TR_NOOP ("Open the audio editor"), Context::mixer, { chord ('E', ctrl) } },
        { "mixer.audioEditorRecord", TR_NOOP ("Open the audio editor and record"), Context::mixer, { chord ('E', shift) } },
        // round 190rx: FL 2026 gives Ctrl+Shift+S to the mixer track menu's File › "Save mixer track state as..." while the
        // Mixer has the keys (checked live: its .fst Save as in Mixer presets, named after the track); elsewhere it stays
        // Save as
        { "mixer.saveTrackState", TR_NOOP ("Save the selected mixer track's state as..."), Context::mixer, { chord ('S', ctrl | shift) } },
        { "mixer.soloSelected", TR_NOOP ("Solo the selected mixer track(s)"), Context::mixer, { chord ('S') } },
        { "mixer.altSoloSelected", TR_NOOP ("Alt solo the selected mixer track(s) (with the tracks that feed them)"), Context::mixer, { chord ('S', alt) } },
        { "mixer.renderArmed", TR_NOOP ("Disk recording: render the armed tracks to wave file(s)"), Context::mixer, { chord ('R', alt) } },
        { "mixer.renderSelected", TR_NOOP ("Disk recording: render the selected tracks to wave file(s)"), Context::mixer, { chord ('R', shift | alt) } },
        // FL 2026 (round 186c, checked by hand): Del deletes the selected mixer tracks (with FL's question); it never removes
        // an effect, except with the slot's menu open (issue #11, handled by that menu). The effect action stays, unbound.
        { "mixer.deleteTracks", TR_NOOP ("Delete the selected mixer tracks"), Context::mixer, { chord (del) } },
        { "mixer.deleteEffect", TR_NOOP ("Delete the selected effect slot's plugin"), Context::mixer, {} },
        // round 190qh (D2-MX1, D2-MX8; LYNX extras, no key by default): Studio One's clear-and-restore of every solo / mute
        // (also a click on the lit S / M chip in the Mixer's title bar), and the selected insert's input monitoring
        { "mixer.unsoloAll", TR_NOOP ("Un-solo all / restore (mixer)"), Context::global, {} },
        { "mixer.unmuteAll", TR_NOOP ("Un-mute all / restore (mixer)"), Context::global, {} },
        { "mixer.inputMonitoring", TR_NOOP ("Input monitoring on/off (selected mixer track)"), Context::global, {} },
    };

    // numeric keypad 1-9: select patterns 1-9
    static const char* patternIds[] = { "pattern.select1", "pattern.select2", "pattern.select3", "pattern.select4", "pattern.select5",
                                        "pattern.select6", "pattern.select7", "pattern.select8", "pattern.select9" };

    for (int i = 0; i < 9; ++i)
        list.push_back ({ patternIds[i], TR_NOOP ("Select pattern {0}"), Context::global, { chord (numpad1 + i) } });

    // round 190so (issue #312, REAPER's number keys; core/MarkerJump.h): no default key (FL 2026 uses the plain digits in its
    // Playlist); the LYNX extra "Number keys 1-9 jump to time markers" gives them the plain keys
    static const char* markerIds[] = { "playlist.jumpMarker1", "playlist.jumpMarker2", "playlist.jumpMarker3", "playlist.jumpMarker4", "playlist.jumpMarker5",
                                       "playlist.jumpMarker6", "playlist.jumpMarker7", "playlist.jumpMarker8", "playlist.jumpMarker9" };
    for (int i = 0; i < 9; ++i)
        list.push_back ({ markerIds[i], TR_NOOP ("Jump to time marker {0}"), Context::playlist, {} });

    // number keys: mute (plain) / solo (Ctrl) channels 1-10 while the rack has focus
    static const char* muteIds[] = { "rack.mute1", "rack.mute2", "rack.mute3", "rack.mute4", "rack.mute5",
                                     "rack.mute6", "rack.mute7", "rack.mute8", "rack.mute9", "rack.mute10" };
    static const char* soloIds[] = { "rack.solo1", "rack.solo2", "rack.solo3", "rack.solo4", "rack.solo5",
                                     "rack.solo6", "rack.solo7", "rack.solo8", "rack.solo9", "rack.solo10" };

    for (int i = 0; i < 10; ++i)
    {
        const auto digit = i == 9 ? '0' : (char) ('1' + i);
        list.push_back ({ muteIds[i], TR_NOOP ("Mute or unmute channel {0}"), Context::channelRack, { chord (digit) } });
        list.push_back ({ soloIds[i], TR_NOOP ("Solo channel {0}"), Context::channelRack, { chord (digit, ctrl) } });
    }

    return list;
}

bool contextsOverlap (Context a, Context b)
{
    return a == b;
}

// --- tiny JSON reader for {"id": "chord" | ["chord", ...], ...} ---------------------------------
struct Json
{
    const std::string& s;
    std::size_t i = 0;

    void skip()
    {
        while (i < s.size() && std::isspace ((unsigned char) s[i]))
            ++i;
    }

    bool eat (char c)
    {
        skip();
        if (i < s.size() && s[i] == c)
        {
            ++i;
            return true;
        }
        return false;
    }

    std::optional<std::string> string()
    {
        skip();
        if (i >= s.size() || s[i] != '"')
            return std::nullopt;

        std::string out;
        for (++i; i < s.size(); ++i)
        {
            const auto c = s[i];
            if (c == '"')
            {
                ++i;
                return out;
            }
            if (c == '\\' && i + 1 < s.size())
            {
                const auto n = s[++i];
                out += n == 'n' ? '\n' : n == 't' ? '\t' : n;
            }
            else
                out += c;
        }
        return std::nullopt;
    }
};
} // namespace

bool Chord::isPrintable() const noexcept
{
    return key > ' ' && key < 0x7f;
}

std::string displayString (const Chord& c)
{
    // issue #393 (round 190uv): as the platform's menus write it (macOS: "⇧⌘F"; core/KeyText.h)
    return keytext::chordLabel (c, keytext::displayOs());
}

std::string toString (const Chord& c)
{
    std::string out;
    if (c.mods & ctrl)
        out += "Ctrl+";
    if (c.mods & shift)
        out += "Shift+";
    if (c.mods & alt)
        out += "Alt+";

    if (c.key >= f1 && c.key <= f12)
        return out + "F" + std::to_string (c.key - f1 + 1);

    for (const auto& k : keyNames)
        if (k.key == c.key)
            return out + k.name;

    if (c.isPrintable())
        return out + std::string (1, (char) c.key);

    return out + "?";
}

std::optional<Chord> parseChord (const std::string& text)
{
    auto rest = trim (text);
    Chord c;

    // modifiers first ("+" alone, or "Numpad +", is a key, so only split on "+" followed by more text)
    for (;;)
    {
        const auto l = lower (rest);
        auto take = [&] (const char* prefix, std::uint8_t mod) {
            const std::string p (prefix);
            if (l.size() > p.size() && l.compare (0, p.size(), p) == 0)
            {
                c.mods |= mod;
                rest = trim (rest.substr (p.size()));
                return true;
            }
            return false;
        };

        if (! (take ("ctrl+", ctrl) || take ("shift+", shift) || take ("alt+", alt)))
            break;
    }

    const auto name = lower (rest);

    if (name.empty())
        return std::nullopt;

    if (name.size() >= 2 && name[0] == 'f' && std::all_of (name.begin() + 1, name.end(), [] (char ch) { return std::isdigit ((unsigned char) ch); }))
    {
        // round 190xd (W6-L-4: "F99999999999" in keys.json threw std::out_of_range and stopped every start)
        const auto n = safenum::readInt (name.substr (1)).value_or (0);
        if (n < 1 || n > 12)
            return std::nullopt;
        c.key = f1 + n - 1;
        return c;
    }

    for (const auto& k : keyNames)
        if (lower (k.name) == name)
        {
            c.key = k.key;
            return c;
        }

    if (name == "del")
        c.key = del;
    else if (name == "ins")
        c.key = insert;
    else if (name == "escape")
        c.key = escape;
    else if (name == "return")
        c.key = enter;
    else if (rest.size() == 1 && rest[0] > ' ' && rest[0] < 0x7f)
        c.key = std::toupper ((unsigned char) rest[0]);
    else
        return std::nullopt;

    return c;
}

const std::vector<Action>& actions()
{
    static const auto list = makeActions();
    return list;
}

bool isShown (const Action& a) noexcept
{
    return trackerview::shown || (a.context != Context::tracker && std::string_view (a.id) != "view.tracker");
}

const Action* findAction (const std::string& id)
{
    for (const auto& a : actions())
        if (id == a.id)
            return &a;

    return nullptr;
}

int typingPianoNote (int key, int octave, int root) noexcept
{
    const auto base = 12 * typingpiano::clampOctave (octave) + typingpiano::clampRoot (root); // octave 4 -> 48
    const auto inRange = [] (int n) { return n >= 0 && n <= 127 ? n : -1; };
    static const char lowerRow[] = "ZSXDCVGBHNJM";
    static const char upperRow[] = "Q2W3ER5T6Y7UI9O0P";
    const auto c = key >= 'a' && key <= 'z' ? key - 'a' + 'A' : key;

    for (int i = 0; lowerRow[i] != 0; ++i)
        if (lowerRow[i] == c)
            return inRange (base + i);

    for (int i = 0; upperRow[i] != 0; ++i)
        if (upperRow[i] == c)
            return inRange (base + 12 + i);

    return -1;
}

namespace
{
struct TypingLayout
{
    const char* name;
    const char* keys; // one token per layoutKeys character: notes at octave 4, root C ("60,64,67" a chord), "-" LOCK, "~" FREE
};

constexpr int firstTypingScanCode = 0x02, lastTypingScanCode = 0x35;
constexpr int firstScanCode = firstTypingScanCode, lastScanCode = lastTypingScanCode;

// The printable keys of FL's .scr files, in their line order (FL reads a file's lines as the scan codes 2..0x35 of a US
// keyboard: number row, Q row, A row with ` , \ then the Z row; the Backspace, Tab, Enter, Ctrl / Caps and Shift lines
// are FREE in every file, so they are left out). LYNX matches the keys by character.
constexpr char layoutKeys[] = "1234567890-=QWERTYUIOP[]ASDFGHJKL;'`\\ZXCVBNM,./";

// FL 2026's System/Config/Typing to piano/*.scr, written as data (note names converted with C5 = 60), in the order of
// FL's Layout menu (by name). FL's parser (FUN_00661f70) reads FREE as -2: the key sends no note and stays a shortcut;
// LOCK as -1: no note and no shortcut. A key missing from a file is FREE (FUN_01182670 fills the table with -2 first).
const TypingLayout typingLayouts[] = {
        { "Layout FPC (C4)", "49 55 51 53 88 89 90 91 - - - - 48 47 45 43 84 85 86 87 - - - - 40 38 46 44 80 81 82 83 - - - ~ ~ 37 36 42 54 76 77 78 79 - -" },
        { "Layout Janko", "57 59 61 63 65 67 69 71 73 75 77 79 58 60 62 64 66 68 70 72 74 76 78 80 59 61 63 65 67 69 71 73 75 77 79 ~ ~ 60 62 64 66 68 70 72 74 76 78" },
        { "Layout Performance mode", "0 1 2 3 4 48 49 50 51 52 - - 12 13 14 15 16 60 61 62 63 64 - - 24 25 26 27 28 72 73 74 75 76 - ~ ~ 36 37 38 39 40 84 85 86 87 88" },
        { "Layout Piano", "- 61 63 - 66 68 70 - 73 75 - 78 60 62 64 65 67 69 71 72 74 76 77 79 ~ 49 51 - 54 56 58 - 61 63 - ~ ~ 48 50 52 53 55 57 59 60 62 64" },
        { "Layout Slicex (C4)", "84 85 86 87 88 89 90 91 - - - - 76 77 78 79 80 81 82 83 - - - - 68 69 70 71 72 73 74 75 - - - ~ ~ 60 61 62 63 64 65 66 67 - -" },
        { "Major", "84 86 88 89 91 93 95 96 98 100 101 103 72 74 76 77 79 81 83 84 86 88 89 91 60 62 64 65 67 69 71 72 74 76 77 ~ ~ 48 50 52 53 55 57 59 60 62 64" },
        { "Major + Chords", "60,64,67 62,65,69 64,67,71 65,69,72 67,71,74 69,72,76 71,74,77 72,76,79 74,77,81 76,79,83 77,81,84 79,83,86 72 74 76 77 79 81 83 84 86 88 89 91 60 62 64 65 67 69 71 72 74 76 77 ~ ~ 48 50 52 53 55 57 59 60 62 64" },
        { "Major Bebop", "84 86 88 89 91 92 93 95 96 98 100 101 72 74 76 77 79 80 81 83 84 86 88 89 60 62 64 65 67 68 69 71 72 74 76 ~ ~ 48 50 52 53 55 56 57 59 60 62" },
        { "Major Chordmap", "64,67,72 65,69,74 64,67,71 65,69,72 62,67,71 64,69,72 62,65,71 64,67,72 65,69,74 64,67,71 65,69,72 62,67,71 60,64,67 62,65,69 59,64,67 60,65,69 59,62,67 60,64,69 59,62,65 60,64,67 62,65,69 59,64,67 60,65,69 59,62,67 55,60,64 57,62,65 55,59,64 57,60,65 55,59,62 57,60,64 53,59,62 55,60,64 57,62,65 55,59,64 57,60,65 ~ ~ 36 38 40 41 43 45 47 48 50 52" },
        { "Major Pentatonic", "84 86 88 91 93 96 98 100 103 105 108 110 72 74 76 79 81 84 86 88 91 93 96 98 60 62 64 67 69 72 74 76 79 81 84 ~ ~ 48 50 52 55 57 60 62 64 67 69" },
        { "Minor Harmonic", "84 86 87 89 91 92 95 96 98 99 101 103 72 74 75 77 79 80 83 84 86 87 89 91 60 62 63 65 67 68 71 72 74 75 77 ~ ~ 48 50 51 53 55 56 59 60 62 63" },
        { "Minor Hungarian", "84 86 87 90 91 92 95 96 98 99 102 103 72 74 75 78 79 80 83 84 86 87 90 91 60 62 63 66 67 68 71 72 74 75 78 ~ ~ 48 50 51 54 55 56 59 60 62 63" },
        { "Minor Melodic", "84 86 87 89 91 93 95 96 98 99 101 103 72 74 75 77 79 81 83 84 86 87 89 91 60 62 63 65 67 69 71 72 74 75 77 ~ ~ 48 50 51 53 55 57 59 60 62 63" },
        { "Minor Natural (Aeolian)", "84 86 87 89 91 92 94 96 98 99 101 103 72 74 75 77 79 80 82 84 86 87 89 91 60 62 63 65 67 68 70 72 74 75 77 ~ ~ 48 50 51 53 55 56 58 60 62 63" },
        { "Minor Natural + Chords", "60,63,67 62,65,68 63,67,70 65,68,72 67,70,74 68,72,75 70,74,77 72,75,79 74,77,80 75,79,82 77,80,84 79,82,86 72 74 75 77 79 80 82 84 86 87 89 91 60 62 63 65 67 68 70 72 74 75 77 ~ ~ 48 50 51 53 55 56 58 60 62 63" },
        { "Minor Natural Chordmap", "63,67,72 65,68,74 63,67,70 65,68,72 62,67,70 63,68,72 62,65,70 63,67,72 65,68,74 63,67,70 65,68,72 62,67,70 60,63,67 62,65,68 58,63,67 60,65,68 58,62,67 60,63,68 58,62,65 60,63,67 62,65,68 58,63,67 60,65,68 58,62,67 55,60,63 56,62,65 55,58,63 56,60,65 55,58,62 56,60,63 53,58,62 55,60,63 56,62,65 55,58,63 56,60,65 ~ ~ 36 38 39 41 43 44 46 48 50 51" },
        { "Minor Neopolitan", "84 85 87 89 91 92 95 96 97 99 101 103 72 73 75 77 79 80 83 84 85 87 89 91 60 61 63 65 67 68 71 72 73 75 77 ~ ~ 48 49 51 53 55 56 59 60 61 63" },
        { "Minor Pentatonic", "84 87 89 91 94 96 99 101 103 106 108 111 72 75 77 79 82 84 87 89 91 94 96 99 60 63 65 67 70 72 75 77 79 82 84 ~ ~ 48 51 53 55 58 60 63 65 67 70" },
        { "Other Arabic", "84 85 88 89 91 92 95 96 97 100 101 103 72 73 76 77 79 80 83 84 85 88 89 91 60 61 64 65 67 68 71 72 73 76 77 ~ ~ 48 49 52 53 55 56 59 60 61 64" },
        { "Other Blues", "84 87 89 90 91 94 96 99 101 102 103 106 72 75 77 78 79 82 84 87 89 90 91 94 60 63 65 66 67 70 72 75 77 78 79 ~ ~ 48 51 53 54 55 58 60 63 65 66" },
        { "Other Diminished", "84 86 87 89 90 92 93 95 96 98 99 101 72 74 75 77 78 80 81 83 84 86 87 89 60 62 63 65 66 68 69 71 72 74 75 ~ ~ 48 50 51 53 54 56 57 59 60 62" },
        { "Other Dominant Bebop", "84 86 88 89 91 93 94 95 96 98 100 101 72 74 76 77 79 81 82 83 84 86 88 89 60 62 64 65 67 69 70 71 72 74 76 ~ ~ 48 50 52 53 55 57 58 59 60 62" },
        { "Other Dorian", "84 86 87 89 91 93 94 96 98 99 101 103 72 74 75 77 79 81 82 84 86 87 89 91 60 62 63 65 67 69 70 72 74 75 77 ~ ~ 48 50 51 53 55 57 58 60 62 63" },
        { "Other Enigmatic", "84 85 88 90 92 94 95 97 98 101 103 105 72 73 76 78 80 82 83 85 86 89 91 93 60 61 64 66 68 70 71 73 74 77 79 ~ ~ 48 49 52 54 56 58 59 61 62 65" },
        { "Other Japanese Insen", "84 85 89 91 94 96 97 101 103 106 108 109 72 73 77 79 82 84 85 89 91 94 96 97 60 61 65 67 70 72 73 77 79 82 84 ~ ~ 48 49 53 55 58 60 61 65 67 70" },
        { "Other Locrian", "84 85 87 89 90 92 94 96 97 99 101 102 72 73 75 77 78 80 82 84 85 87 89 90 60 61 63 65 66 68 70 72 73 75 77 ~ ~ 48 49 51 53 54 56 58 60 61 63" },
        { "Other Lydian", "84 86 88 90 91 93 95 96 98 100 102 103 72 74 76 78 79 81 83 84 86 88 90 91 60 62 64 66 67 69 71 72 74 76 78 ~ ~ 48 50 52 54 55 57 59 60 62 64" },
        { "Other Mixolydian", "84 86 88 89 91 93 94 96 98 100 101 103 72 74 76 77 79 81 82 84 86 88 89 91 60 62 64 65 67 69 70 72 74 76 77 ~ ~ 48 50 52 53 55 57 58 60 62 64" },
        { "Other Neopolitan", "84 85 87 89 91 93 95 96 97 99 101 103 72 73 75 77 79 81 83 84 85 87 89 91 60 61 63 65 67 69 71 72 73 75 77 ~ ~ 48 49 51 53 55 57 59 60 61 63" },
        { "Other Phrygian", "84 85 87 89 91 92 94 96 97 99 101 103 72 73 75 77 79 80 82 84 85 87 89 91 60 61 63 65 67 68 70 72 73 75 77 ~ ~ 48 49 51 53 55 56 58 60 61 63" },
        { "Other Whole Tone", "84 86 88 90 92 94 96 98 100 102 104 106 72 74 76 78 80 82 84 86 88 90 92 94 60 62 64 66 68 70 72 74 76 78 80 ~ ~ 48 50 52 54 56 58 60 62 64 66" },
};

// ---- the layout list (round 190qo, issue #270) ------------------------------------------------------------------------
// FL's own layouts (above), then LYNX's chord layouts for FL's other seven-note scales (made by the rule FL's four chord
// files follow, checked against them in the tests), then the .scr files found in FL's "Typing to piano" folder and in
// LYNX's own (setUserLayouts). One entry per layout, its keys parsed once.
struct ParsedLayout
{
    std::string name, folder;
    typingpiano::Source source = typingpiano::Source::fl;
    std::array<TypingKey, sizeof (layoutKeys) - 1> keys {};
};

int keyIndex (int key) noexcept
{
    const auto c = key >= 'a' && key <= 'z' ? key - 'a' + 'A' : key;
    const auto* found = c > 0 && c < 0x7f ? std::strchr (layoutKeys, c) : nullptr;
    return found != nullptr ? (int) (found - layoutKeys) : -1;
}

// one of the tables' tokens: "60,64,67" notes, "-" LOCK (taken, no note), "~" FREE (not taken)
TypingKey parseToken (const std::string& token)
{
    TypingKey k;
    if (token.empty() || token == "~")
        return k;
    k.taken = true;
    const char* t = token.c_str();
    for (char* end = nullptr; *t >= '0' && *t <= '9'; t = *end == ',' ? end + 1 : end)
        k.notes.push_back ((int) std::strtol (t, &end, 10));
    return k;
}

ParsedLayout parseTable (const TypingLayout& table)
{
    ParsedLayout l;
    l.name = table.name;
    std::size_t i = 0;
    const std::string keys = table.keys;
    for (std::size_t at = 0; at <= keys.size() && i < l.keys.size(); ++i)
    {
        const auto end = std::min (keys.find (' ', at), keys.size());
        l.keys[i] = parseToken (keys.substr (at, end - at));
        at = end + 1;
    }
    return l;
}

// The seven steps of a layout whose Z row plays its scale from MIDI 48 (FL's scale files), or {} for another layout.
std::vector<int> sevenStepsOf (const ParsedLayout& l)
{
    std::vector<int> steps;
    const auto z = keyIndex ('Z');
    for (int i = 0; i < 8; ++i)
    {
        const auto& k = l.keys[(std::size_t) (z + i)];
        if (k.notes.size() != 1)
            return {};
        steps.push_back (k.notes.front() - 48);
    }
    if (steps.front() != 0 || steps[7] != 12) // (exactly seven notes to the octave)
        return {};
    steps.pop_back();
    return steps;
}

int stepNote (const std::vector<int>& steps, int index, int root) noexcept
{
    const auto octave = index >= 0 ? index / 7 : -((-index + 6) / 7);
    return root + 12 * octave + steps[(std::size_t) (index - 7 * octave)];
}

// the triad on scale degree `d` (thirds of the scale), its notes placed in the 12 semitones from `low` up
std::vector<int> triadIn (const std::vector<int>& steps, int d, int low)
{
    std::vector<int> notes;
    for (int third = 0; third < 3; ++third)
    {
        const auto n = stepNote (steps, d + 2 * third, 60);
        notes.push_back (low + ((n - low) % 12 + 12) % 12);
    }
    std::sort (notes.begin(), notes.end());
    return notes;
}

ParsedLayout chordsLayout (const ParsedLayout& scale, const std::string& name)
{
    // FL's "Major + Chords" / "Minor Natural + Chords": the scale's own layout, its number row the scale's triads in root
    // position, one degree per key from the root at MIDI 60 (key 1 = I, key 2 = ii... key = = the 12th degree up)
    auto l = scale;
    l.name = name;
    l.source = typingpiano::Source::lynx;
    const auto steps = sevenStepsOf (scale);
    for (int k = 0; k < 12; ++k)
    {
        auto& key = l.keys[(std::size_t) keyIndex ("1234567890-="[k])];
        key.taken = true;
        key.notes = { stepNote (steps, k, 60), stepNote (steps, k + 2, 60), stepNote (steps, k + 4, 60) };
    }
    return l;
}

ParsedLayout chordmapLayout (const ParsedLayout& scale, const std::string& name)
{
    // FL's "Major Chordmap" / "Minor Natural Chordmap": the Q row plays the triads of degrees 1..7 (then 1..5 again),
    // each in the 12 semitones from the scale's note below the root at MIDI 60; the number row the same chords with their
    // lowest note an octave up, the A row with their highest an octave down; the Z row the scale from MIDI 36
    ParsedLayout l;
    l.name = name;
    l.source = typingpiano::Source::lynx;
    const auto steps = sevenStepsOf (scale);
    const auto low = stepNote (steps, -1, 60);
    const auto set = [&l] (char c, std::vector<int> notes) {
        auto& key = l.keys[(std::size_t) keyIndex (c)];
        key.taken = true;
        key.notes = std::move (notes);
    };
    for (int k = 0; k < 12; ++k)
    {
        const auto chord = triadIn (steps, k % 7, low);
        set ("QWERTYUIOP[]"[k], chord);
        auto up = chord;
        up.front() += 12;
        std::sort (up.begin(), up.end());
        set ("1234567890-="[k], up);
        if (k < 11)
        {
            auto down = chord;
            down.back() -= 12;
            std::sort (down.begin(), down.end());
            set ("ASDFGHJKL;'"[k], down);
        }
    }
    for (int k = 0; k < 10; ++k)
        set ("ZXCVBNM,./"[k], { stepNote (steps, k, 36) });
    return l;
}

struct Registry
{
    std::vector<ParsedLayout> list;
    std::size_t builtIn = 0; // FL's and LYNX's; the user's files follow
};

Registry& registry()
{
    static Registry r = [] {
        Registry made;
        for (const auto& table : typingLayouts)
            made.list.push_back (parseTable (table));
        // LYNX's "+ Chords" and "Chordmap" for every FL seven-note scale FL ships without them, in FL's menu order
        std::vector<ParsedLayout> extra;
        for (const auto& l : made.list)
        {
            // (FL's scales only: not the "Layout ..." key layouts, whose Z row is the white keys too)
            if (l.name.rfind ("Layout ", 0) == 0 || sevenStepsOf (l).empty() || l.name.find ("Chord") != std::string::npos)
                continue;
            auto base = l.name;
            if (const auto paren = base.find (" ("); paren != std::string::npos) // ("Minor Natural (Aeolian)" -> "Minor Natural")
                base = base.substr (0, paren);
            const auto exists = [&made] (const std::string& n) {
                return std::any_of (made.list.begin(), made.list.end(), [&n] (const ParsedLayout& x) { return x.name == n; });
            };
            if (! exists (base + " + Chords"))
                extra.push_back (chordsLayout (l, base + " + Chords"));
            if (! exists (base + " Chordmap"))
                extra.push_back (chordmapLayout (l, base + " Chordmap"));
        }
        made.list.insert (made.list.end(), extra.begin(), extra.end());
        made.builtIn = made.list.size();
        return made;
    }();
    return r;
}

const TypingKey* layoutKey (int key, int layout) noexcept
{
    const auto& list = registry().list;
    const auto i = keyIndex (key);
    if (i < 0 || layout < 0 || layout >= (int) list.size())
        return nullptr;
    return &list[(std::size_t) layout].keys[(std::size_t) i];
}
} // namespace

int typingpiano::layoutCount() noexcept
{
    return (int) registry().list.size();
}

const char* typingpiano::layoutName (int layout) noexcept
{
    return layout >= 0 && layout < layoutCount() ? registry().list[(std::size_t) layout].name.c_str() : "";
}

typingpiano::Source typingpiano::layoutSource (int layout) noexcept
{
    return layout >= 0 && layout < layoutCount() ? registry().list[(std::size_t) layout].source : Source::fl;
}

std::string typingpiano::layoutFolder (int layout)
{
    return layout >= 0 && layout < layoutCount() ? registry().list[(std::size_t) layout].folder : std::string();
}

int typingpiano::layoutIndex (const std::string& name) noexcept
{
    const auto& list = registry().list;
    for (std::size_t i = 0; i < list.size(); ++i)
        if (name == list[i].name)
            return (int) i;
    return pianoLayout();
}

int typingpiano::pianoLayout() noexcept
{
    const auto& list = registry().list;
    for (std::size_t i = 0; i < list.size(); ++i)
        if (list[i].name == "Layout Piano")
            return (int) i;
    return 0;
}

int typingpiano::performanceLayout() noexcept
{
    const auto& list = registry().list;
    for (std::size_t i = 0; i < list.size(); ++i)
        if (list[i].name == "Layout Performance mode" && list[i].source == Source::fl)
            return (int) i;
    return -1;
}

// FL's .scr format ("01 Typing Keyboard Layouts Explained.txt" in FL's folder; FL's parser FUN_00661f70): line N is the
// key at PC scan code N + 2 (the number row, Backspace, Tab, the Q row, Enter, Ctrl, the A row, `, left Shift, \, the
// Z row); FREE = no note, still a shortcut; LOCK = no note and no shortcut; a note as a MIDI number ("60") or a name
// with FL's octaves ("C5" = 60, "C#5", "Db5"); a chord as notes separated by commas. Missing lines are FREE.
bool typingpiano::parseScr (const std::string& text, std::array<TypingKey, 47>& keys)
{
    static_assert (sizeof (layoutKeys) - 1 == 47);
    keys = {};
    bool any = false;
    std::size_t at = 0;
    for (int line = 0; at <= text.size() && line + firstScanCode <= lastScanCode; ++line)
    {
        auto end = text.find ('\n', at);
        if (end == std::string::npos)
            end = text.size();
        std::string raw = text.substr (at, end - at);
        at = end + 1;
        std::string t;
        for (const auto c : raw)
            if (! std::isspace ((unsigned char) c))
                t += (char) std::toupper ((unsigned char) c);
        const auto us = usKeyOfScanCode (line + firstScanCode);
        const auto i = us != 0 ? keyIndex (us) : -1;
        if (i < 0 || t.empty() || t == "FREE")
            continue;
        auto& key = keys[(std::size_t) i];
        if (t == "LOCK")
        {
            key.taken = true;
            any = true;
            continue;
        }
        std::vector<int> notes;
        bool ok = true;
        std::size_t p = 0;
        while (ok && p < t.size())
        {
            auto q = t.find (',', p);
            if (q == std::string::npos)
                q = t.size();
            const auto part = t.substr (p, q - p);
            p = q + 1;
            int n = -1;
            if (! part.empty() && std::isdigit ((unsigned char) part[0]))
                n = (int) std::clamp (safenum::toLongLong (part, -1), -1LL, 128LL); // (round 190xd: no overflow on long digits)
            else if (! part.empty() && part[0] >= 'A' && part[0] <= 'G')
            {
                static const int pcs[] = { 9, 11, 0, 2, 4, 5, 7 }; // A B C D E F G
                auto pc = pcs[part[0] - 'A'];
                std::size_t j = 1;
                if (j < part.size() && part[j] == '#')
                    ++pc, ++j;
                else if (j < part.size() && part[j] == 'B')
                    --pc, ++j;
                // (round 190xd, UBSan: a long octave number overflowed 12 * octave; any octave outside -2..12 is no MIDI note)
                if (j < part.size() && (std::isdigit ((unsigned char) part[j]) || part[j] == '-'))
                {
                    // (as std::atoi: no digits after the sign reads 0; a number too long for 64 bits is no octave)
                    const auto rest = part.substr (j);
                    const auto digits = rest.find_first_of ("0123456789") != std::string::npos;
                    const auto octave = digits ? safenum::toLongLong (rest, 1000) : 0LL;
                    if (octave >= -2 && octave <= 12)
                        n = 12 * (int) octave + pc;
                }
            }
            if (n < 0 || n > 127)
                ok = false;
            else
                notes.push_back (n);
        }
        if (! ok || notes.empty())
            continue; // (a line FL can't read either: the key stays free)
        key.taken = true;
        key.notes = std::move (notes);
        any = true;
    }
    return any;
}

void typingpiano::setUserLayouts (const std::vector<UserLayout>& files)
{
    auto& r = registry();
    r.list.resize (r.builtIn);
    for (const auto& f : files)
    {
        ParsedLayout l;
        l.name = f.name;
        l.folder = f.folder;
        l.source = Source::user;
        std::array<TypingKey, 47> keys;
        if (! parseScr (f.text, keys))
            continue;
        std::copy (keys.begin(), keys.end(), l.keys.begin());
        const auto same = std::any_of (r.list.begin(), r.list.end(), [&l] (const ParsedLayout& x) { return x.name == l.name && x.folder == l.folder; });
        if (! same) // (FL's own files, also in FL's folder, are listed once: the built-in ones)
            r.list.push_back (std::move (l));
    }
}

std::string typingpiano::chordRuleCheck()
{
    // LYNX's chord layouts are made by the rule FL's own four chord files follow: made again from FL's scales, they must
    // give those files key for key
    const auto& list = registry().list;
    const auto find = [&list] (const std::string& n) -> const ParsedLayout* {
        for (const auto& l : list)
            if (l.name == n && l.source == Source::fl)
                return &l;
        return nullptr;
    };
    std::string why;
    for (const auto* scale : { "Major", "Minor Natural (Aeolian)" })
    {
        const auto base = std::string (scale) == "Major" ? std::string ("Major") : std::string ("Minor Natural");
        const auto* s = find (scale);
        const auto* plus = find (base + " + Chords");
        const auto* map = find (base + " Chordmap");
        if (s == nullptr || plus == nullptr || map == nullptr)
            return "missing FL layout for " + base;
        const auto a = chordsLayout (*s, "x"), b = chordmapLayout (*s, "y");
        for (std::size_t i = 0; i < a.keys.size(); ++i)
        {
            if (a.keys[i].notes != plus->keys[i].notes || a.keys[i].taken != plus->keys[i].taken)
                why += base + " + Chords key " + layoutKeys[i] + "; ";
            if (b.keys[i].notes != map->keys[i].notes || b.keys[i].taken != map->keys[i].taken)
                why += base + " Chordmap key " + layoutKeys[i] + "; ";
        }
    }
    return why.empty() ? "OK" : why;
}

TypingKey typingPianoKey (int key, int octave, int root, int layout)
{
    TypingKey out;
    const auto* k = layoutKey (key, layout);
    if (k == nullptr || ! k->taken) // FREE (or not in the layout): the key stays a shortcut
        return out;

    out.taken = true; // (FL's key handler FUN_011828c0 reports any token but FREE as handled, even with no note)
    // FL's note: the table's + root + 12 x the octave offset (KbC2..KbC6 = -2..2), for every layout (FUN_011828c0)
    const auto shift = 12 * (typingpiano::clampOctave (octave) - typingpiano::defaultOctave) + typingpiano::clampRoot (root);
    for (const auto n0 : k->notes)
        if (const auto n = n0 + shift; n >= 0 && n <= 127)
            out.notes.push_back (n);
    return out;
}

std::vector<int> typingPianoNotes (int key, int octave, int root, int layout)
{
    return typingPianoKey (key, octave, root, layout).notes;
}

namespace
{
// layoutKeys by PC scan code (set 1): 0x02..0x0D the number row, 0x10..0x1B the Q row, 0x1E..0x28 the A row, 0x29 `,
// 0x2B \, 0x2C..0x35 the Z row (the gaps are Backspace / Tab, Enter / Ctrl and the left Shift)
constexpr char usKeyByScanCode[] = "1234567890-=\0\0QWERTYUIOP[]\0\0ASDFGHJKL;'`\0\\ZXCVBNM,./";
static_assert (sizeof (usKeyByScanCode) - 1 == lastTypingScanCode - firstTypingScanCode + 1);
} // namespace

int typingpiano::usKeyOfScanCode (int scanCode) noexcept
{
    return scanCode >= firstTypingScanCode && scanCode <= lastTypingScanCode ? (int) (unsigned char) usKeyByScanCode[scanCode - firstTypingScanCode] : 0;
}

int typingpiano::scanCodeOfUsKey (int key) noexcept
{
    const auto c = key >= 'a' && key <= 'z' ? key - 'a' + 'A' : key;
    for (int scan = firstTypingScanCode; scan <= lastTypingScanCode; ++scan)
        if (c > 0 && usKeyOfScanCode (scan) == c)
            return scan;
    return 0;
}

int typingpiano::physicalKey (int keyCode, const ScanCodeLookup& scanCodeOf)
{
    const auto scanCode = scanCodeOf != nullptr ? scanCodeOf (keyCode) : 0;
    return scanCode > 0 ? usKeyOfScanCode (scanCode) : keyCode;
}

KeyMap::KeyMap() : KeyMap (oskeys::keymapPlatform())
{
}

KeyMap::KeyMap (oskeys::Platform p) : plat (p)
{
    const auto& list = actions();
    std::vector<oskeys::ActionKeys> all;
    all.reserve (list.size());
    for (const auto& a : list)
        all.push_back ({ a.id, (int) a.context, &a.defaults });
    platDefaults = oskeys::platformDefaults (all, p);
    resetToDefaults();
}

void KeyMap::resetToDefaults()
{
    chords.clear();
    ctrlNTakenByUser = false;
    movedTaken.clear();
    userSet.assign (actions().size(), 0);

    for (std::size_t i = 0; i < actions().size(); ++i)
        chords.push_back (defaultChords (i));
}

// round 190uk: a key this platform moved to an action (⇧⌘H for Stop sound on a Mac) that one of the user's own bindings
// already uses in a place that meets the action's stays the user's: the action's default goes without it
void KeyMap::refreshMoved()
{
    const auto& list = actions();
    std::vector<Chord> taken;
    for (std::size_t i = 0; i < list.size(); ++i)
        for (const auto& c : platDefaults[i])
            if (std::find (list[i].defaults.begin(), list[i].defaults.end(), c) == list[i].defaults.end())
                for (std::size_t u = 0; u < list.size(); ++u)
                    if (u != i && userSet[u]
                        && (list[u].context == list[i].context || list[u].context == Context::global || list[i].context == Context::global)
                        && std::find (chords[u].begin(), chords[u].end(), c) != chords[u].end()
                        && std::find (taken.begin(), taken.end(), c) == taken.end())
                        taken.push_back (c);
    if (taken == movedTaken)
        return;
    std::vector<char> atDefault (list.size());
    for (std::size_t i = 0; i < list.size(); ++i)
        atDefault[i] = ! userSet[i] && chords[i] == defaultChords (i);
    movedTaken = std::move (taken);
    for (std::size_t i = 0; i < list.size(); ++i)
        if (atDefault[i])
            chords[i] = defaultChords (i);
}

int KeyMap::plainOfNumpad (int key) noexcept
{
    // (round 193c, 192d: the digits too; 0.1.35.1 on Linux saved a key recorded on Numpad 1 as the plain '1')
    if (key >= numpad0 && key <= numpad9)
        return '0' + (key - numpad0);
    return key == numpadPlus ? '+' : key == numpadMinus ? '-' : key == numpadMultiply ? '*' : key == numpadDivide ? '/' : 0;
}

Chord KeyMap::numpadFallback (const Chord& c, Context focus) const
{
    const auto plainKey = plainOfNumpad (c.key);
    if (plainKey == 0)
        return c;
    // (Q91, round 193c: the place's own actions and the global ones; a key in another place is not this key's)
    const auto here = [focus] (const Action& a) { return a.context == focus || a.context == Context::global; };
    const auto userHere = [this, &here] (const Chord& chord) {
        for (std::size_t i = 0; i < chords.size(); ++i)
            if (userSet[i] && here (actions()[i]) && isShown (actions()[i])
                && std::find (chords[i].begin(), chords[i].end(), chord) != chords[i].end())
            {
                const auto defaults = defaultChords (i);
                if (std::find (defaults.begin(), defaults.end(), chord) == defaults.end())
                    return true;
            }
        return false;
    };
    const auto boundHere = [this, &here] (const Chord& chord) {
        for (std::size_t i = 0; i < chords.size(); ++i)
            if (here (actions()[i]) && isShown (actions()[i]) && std::find (chords[i].begin(), chords[i].end(), chord) != chords[i].end())
                return true;
        return false;
    };
    if (userHere (c))
        return c;
    auto plain = c;
    plain.key = plainKey;
    if (userHere (plain))
        return plain;
    // (a digit only for the user's own key: a default on the plain digit, Alt+1's Open recent project or the Piano roll's
    // Ctrl+1, never takes the keypad's digit, which stays FL's Select pattern or nothing)
    if (c.key >= numpad0 && c.key <= numpad9)
        return c;
    return boundHere (c) || ! boundHere (plain) ? c : plain;
}

bool KeyMap::userBinds (const Chord& c) const
{
    if (! c.isValid())
        return false;
    for (std::size_t i = 0; i < chords.size(); ++i)
        if (userSet[i] && isShown (actions()[i]) && std::find (chords[i].begin(), chords[i].end(), c) != chords[i].end())
        {
            const auto defaults = defaultChords (i);
            if (std::find (defaults.begin(), defaults.end(), c) == defaults.end())
                return true;
        }
    return false;
}

std::vector<Chord> KeyMap::flNewProjectChords()
{
    return {}; // FL 2026's File › New has no key of its own (live check, round 190rs)
}

const char* shortcutSetId (ShortcutSet set) noexcept
{
    return set == ShortcutSet::liveReaper ? "liveReaper" : "fl";
}

ShortcutSet shortcutSetFromId (const std::string& id) noexcept
{
    return id == "liveReaper" ? ShortcutSet::liveReaper : ShortcutSet::fl;
}

const char* shortcutSetName (ShortcutSet set) noexcept
{
    return set == ShortcutSet::liveReaper ? TR_NOOP ("Live / Reaper style") : TR_NOOP ("FL Studio");
}

// Issue #412 (round 190vq): the "Live / Reaper style" set's moves over FL's defaults
std::vector<Chord> KeyMap::defaultChords (std::size_t index) const
{
    auto out = flDefaultChords (index);
    if (keySet != ShortcutSet::liveReaper)
        return out;
    const std::string id (actions()[index].id);
    const Chord ctrlD { 'D', ctrl }, ctrlB { 'B', ctrl };
    if (id == "pianoRoll.duplicate" || id == "playlist.duplicate")
    {
        if (std::find (out.begin(), out.end(), ctrlB) != out.end() && std::find (out.begin(), out.end(), ctrlD) == out.end())
            out.insert (out.begin(), ctrlD); // (Ctrl+D first: the menus and the F1 sheet show it; Ctrl+B still works)
    }
    else if (id == "pianoRoll.deselect" || id == "playlist.deselect")
    {
        for (auto& c : out)
            if (c == ctrlD)
                c = Chord { 'A', (std::uint8_t) (ctrl | shift) };
    }
    return out;
}

void KeyMap::setShortcutSet (ShortcutSet set)
{
    if (set == keySet)
        return;
    const auto& list = actions();
    std::vector<char> atDefault (list.size());
    for (std::size_t i = 0; i < list.size(); ++i)
        atDefault[i] = ! userSet[i] && chords[i] == defaultChords (i);
    keySet = set;
    for (std::size_t i = 0; i < list.size(); ++i)
        if (atDefault[i])
            chords[i] = defaultChords (i);
}

std::vector<Chord> KeyMap::flDefaultChords (std::size_t index) const
{
    const auto& a = actions()[index];
    auto base = platDefaults[index]; // (round 190uk: FL's defaults with the keys this platform keeps moved)
    if (! movedTaken.empty())
        base.erase (std::remove_if (base.begin(), base.end(),
                                    [&] (const Chord& c) {
                                        return std::find (movedTaken.begin(), movedTaken.end(), c) != movedTaken.end()
                                               && std::find (a.defaults.begin(), a.defaults.end(), c) == a.defaults.end();
                                    }),
                    base.end());
    if (! flFile)
        return base;
    const std::string id (a.id);
    if (id == "file.new")
        return flNewProjectChords();
    if (id == "file.saveNewVersion")
    {
        auto out = base;
        if (! ctrlNTakenByUser)
            out.insert (out.begin(), Chord { 'N', ctrl });
        return out;
    }
    return base;
}

std::vector<Chord> KeyMap::defaultsFor (const std::string& actionId) const
{
    const auto& list = actions();
    for (std::size_t i = 0; i < list.size(); ++i)
        if (actionId == list[i].id)
            return defaultChords (i);
    return {};
}

void KeyMap::setFlFileKeys (bool on)
{
    if (on == flFile)
        return;
    const auto& list = actions();
    std::vector<char> atDefault (list.size());
    for (std::size_t i = 0; i < list.size(); ++i)
        atDefault[i] = ! userSet[i] && chords[i] == defaultChords (i);
    flFile = on;
    // a binding of the user's own (an action away from its defaults) that uses Ctrl+N keeps it
    ctrlNTakenByUser = false;
    const Chord ctrlN { 'N', ctrl };
    for (std::size_t i = 0; i < list.size(); ++i)
        if (! atDefault[i] && std::find (chords[i].begin(), chords[i].end(), ctrlN) != chords[i].end())
            ctrlNTakenByUser = true;
    for (std::size_t i = 0; i < list.size(); ++i)
        if (atDefault[i])
            chords[i] = defaultChords (i);
}

bool KeyMap::playsNote (const Chord& c, bool typingPiano) noexcept
{
    return typingPiano && (c.mods & (ctrl | alt | shift)) == 0 && typingPianoNote (c.key) >= 0;
}

std::string KeyMap::findFromSecondaryWindow (const Chord& c, bool typingIntoText, bool typingPiano) const
{
    if (! c.isValid() || c.key == escape) // (Esc closes the window)
        return {};
    const auto editingKey = c.isPrintable() || c.key == space || c.key == enter || c.key == tab || c.key == backspace || c.key == del
                            || c.key == insert || (c.key >= up && c.key <= end);
    if (typingIntoText && editingKey && (c.mods & (ctrl | alt)) == 0)
        return {};
    if (auto own = findUserBound (c, Context::global, typingPiano); ! own.empty())
        return own;
    return find (c, Context::global, typingPiano);
}

// Round 190so: an action of the focused panel marked beforePiano that has chord `c` (FL's Playlist 7 / 8 / 9).
std::string KeyMap::findBeforePiano (const Chord& c, Context focus) const
{
    if (focus == Context::global)
        return {};
    const auto& list = actions();
    for (std::size_t i = 0; i < list.size(); ++i)
        if (list[i].beforePiano && list[i].context == focus && std::find (chords[i].begin(), chords[i].end(), c) != chords[i].end())
            return list[i].id;
    return {};
}

std::string KeyMap::findUserBound (const Chord& c, Context focus, bool typingPiano) const
{
    if (! c.isValid())
        return {};
    if (typingPiano && ! findBeforePiano (c, focus).empty())
        return {}; // (round 190so: find() gives it to the panel before the typing piano)
    if (playsNote (c, typingPiano))
        return {};

    const auto plainPrintable = c.isPrintable() && (c.mods & (ctrl | alt | shift)) == 0; // (issue #551: Shift + a letter plays no note)
    const auto& list = actions();
    const Action* globalMatch = nullptr;

    for (std::size_t i = 0; i < list.size(); ++i)
    {
        const auto& a = list[i];
        if (! isShown (a))
            continue;

        const auto defaults = defaultChords (i);
        if ((a.context != Context::global && a.context != focus) || chords[i] == defaults)
            continue;
        if (std::find (chords[i].begin(), chords[i].end(), c) == chords[i].end()
            || std::find (defaults.begin(), defaults.end(), c) != defaults.end())
            continue; // (a default key keeps its usual priority)
        if (typingPiano && plainPrintable && ! a.whilePiano)
            continue;
        if (a.context == focus && focus != Context::global)
            return a.id;
        if (globalMatch == nullptr)
            globalMatch = &a;
    }

    return globalMatch != nullptr ? globalMatch->id : std::string();
}

std::vector<std::string> KeyMap::shadowedBy (const Chord& c, const std::string& actionId) const
{
    std::vector<std::string> out;
    const auto* owner = findAction (actionId);
    if (owner == nullptr || ! c.isValid())
        return out;

    const auto& list = actions();
    for (std::size_t i = 0; i < list.size(); ++i)
    {
        const auto& a = list[i];
        if (actionId == a.id || a.context == owner->context || ! isShown (a))
            continue;
        if (owner->context != Context::global && a.context != Context::global)
            continue; // two different panels never meet
        if (std::find (chords[i].begin(), chords[i].end(), c) != chords[i].end())
            out.push_back (a.id);
    }
    return out;
}

std::string KeyMap::find (const Chord& c, Context focus, bool typingPiano) const
{
    if (! c.isValid())
        return {};
    if (typingPiano) // (round 190so) the focused panel's keys that come before the typing piano
        if (auto first = findBeforePiano (c, focus); ! first.empty())
            return first;
    if (playsNote (c, typingPiano))
        return {};

    const auto plainPrintable = c.isPrintable() && (c.mods & (ctrl | alt | shift)) == 0; // (issue #551: Shift + a letter plays no note)
    const auto& list = actions();
    const Action* globalMatch = nullptr;

    for (std::size_t i = 0; i < list.size(); ++i)
    {
        const auto& a = list[i];

        if ((a.context != Context::global && a.context != focus) || ! isShown (a))
            continue;

        if (std::find (chords[i].begin(), chords[i].end(), c) == chords[i].end())
            continue;

        if (typingPiano && plainPrintable && ! a.whilePiano)
            continue;

        if (a.context == focus && focus != Context::global)
            return a.id; // the focused panel wins

        if (globalMatch == nullptr)
            globalMatch = &a;
    }

    return globalMatch != nullptr ? globalMatch->id : std::string();
}

std::string KeyMap::findToolWithAlt (const Chord& c, Context focus, bool typingPiano) const
{
    if (! typingPiano || (c.mods & (ctrl | shift | alt)) != alt || c.key < 'A' || c.key > 'Z' || ! find (c, focus, typingPiano).empty())
        return {};
    auto plain = c;
    plain.mods = none;
    const auto id = find (plain, focus, false);
    return id.rfind ("playlist.tool.", 0) == 0 || id.rfind ("pianoRoll.tool.", 0) == 0 ? id : std::string();
}

const std::vector<Chord>& KeyMap::chordsFor (const std::string& actionId) const
{
    static const std::vector<Chord> empty;
    const auto& list = actions();

    for (std::size_t i = 0; i < list.size(); ++i)
        if (actionId == list[i].id)
            return isShown (list[i]) ? chords[i] : empty; // (#486: a hidden action's keys run nothing, so nothing names them)

    return empty;
}

void KeyMap::setChords (const std::string& actionId, std::vector<Chord> newChords)
{
    const auto& list = actions();

    for (std::size_t i = 0; i < list.size(); ++i)
        if (actionId == list[i].id)
        {
            chords[i] = std::move (newChords);
            userSet[i] = 1;
        }
    if (! loading)
        refreshMoved();
}

bool KeyMap::loadJson (const std::string& json, std::vector<std::string>* errors)
{
    Json p { json };
    auto fail = [&] (const std::string& message) {
        if (errors != nullptr)
            errors->push_back (message);
    };

    if (! p.eat ('{'))
        return false;

    if (p.eat ('}'))
        return true;

    int version = 1;
    std::vector<std::pair<std::string, std::vector<Chord>>> entries;
    for (;;)
    {
        const auto id = p.string();

        if (! id || ! p.eat (':'))
            return false;

        std::vector<std::string> values;

        if (p.eat ('['))
        {
            if (! p.eat (']'))
                for (;;)
                {
                    const auto v = p.string();
                    if (! v)
                        return false;
                    values.push_back (*v);
                    if (p.eat (']'))
                        break;
                    if (! p.eat (','))
                        return false;
                }
        }
        else if (const auto v = p.string())
        {
            if (! trim (*v).empty())
                values.push_back (*v);
        }
        else
            return false;

        if (*id == "$keymap")
            version = values.empty() ? 0 : std::atoi (values.front().c_str());
        else if (findAction (*id) == nullptr)
            fail ("unknown action: " + *id);
        else
        {
            std::vector<Chord> parsed;

            for (const auto& v : values)
                if (const auto c = parseChord (v))
                    parsed.push_back (*c);
                else
                    fail ("unreadable key for " + *id + ": " + v);

            entries.emplace_back (*id, std::move (parsed));
        }

        if (p.eat ('}'))
            break;

        if (! p.eat (','))
            return false;
    }

    // round 190uk: an older file (no "$keymap") that names FL's own default keys for an action whose defaults moved on this
    // platform: those were the defaults then, not the user's choice; the action keeps this platform's defaults
    loading = true;
    for (auto& [id, parsed] : entries)
    {
        if (version < fileVersion)
            if (const auto* a = findAction (id); a != nullptr && parsed == a->defaults && defaultsFor (id) != a->defaults)
                continue;
        setChords (id, std::move (parsed));
    }
    loading = false;
    refreshMoved();
    return true;
}

std::string KeyMap::toJson() const
{
    std::string out = "{\n";
    const auto& list = actions();

    for (std::size_t i = 0; i < list.size(); ++i)
    {
        out += "  \"" + std::string (list[i].id) + "\": [";

        for (std::size_t k = 0; k < chords[i].size(); ++k)
            out += (k > 0 ? ", \"" : "\"") + toString (chords[i][k]) + "\"";

        out += i + 1 < list.size() ? "],\n" : "]\n";
    }

    return out + "}\n";
}

std::vector<KeyMap::Binding> KeyMap::functionKeyBindings() const
{
    std::vector<Binding> out;
    const auto& list = actions();
    for (std::size_t i = 0; i < list.size(); ++i)
        for (const auto& c : chords[i])
            if (c.key >= f1 && c.key <= f12 && isShown (list[i]))
                out.push_back ({ c, list[i].id, list[i].context });
    // plain, Shift, Ctrl, Alt, then the combinations; global before a panel's own
    auto modRank = [] (std::uint8_t m) {
        switch (m)
        {
            case none: return 0;
            case shift: return 1;
            case ctrl: return 2;
            case alt: return 3;
            default: return 4 + (int) m;
        }
    };
    std::stable_sort (out.begin(), out.end(), [&] (const Binding& a, const Binding& b) {
        if (a.chord.key != b.chord.key)
            return a.chord.key < b.chord.key;
        if (a.chord.mods != b.chord.mods)
            return modRank (a.chord.mods) < modRank (b.chord.mods);
        return (int) a.context < (int) b.context;
    });
    return out;
}

std::vector<std::pair<std::string, std::string>> KeyMap::conflicts() const
{
    std::vector<std::pair<std::string, std::string>> out;
    const auto& list = actions();

    for (std::size_t a = 0; a < list.size(); ++a)
        for (std::size_t b = a + 1; b < list.size(); ++b)
        {
            if (! contextsOverlap (list[a].context, list[b].context) || ! isShown (list[a]) || ! isShown (list[b]))
                continue;

            for (const auto& c : chords[a])
                if (std::find (chords[b].begin(), chords[b].end(), c) != chords[b].end())
                {
                    out.push_back ({ list[a].id, list[b].id });
                    break;
                }
        }

    return out;
}
std::vector<std::string> KeyMap::actionsWith (const Chord& chord, Context context, const std::string& except) const
{
    std::vector<std::string> out;
    const auto& list = actions();

    for (std::size_t i = 0; i < list.size(); ++i)
        if (list[i].context == context && except != list[i].id && isShown (list[i])
            && std::find (chords[i].begin(), chords[i].end(), chord) != chords[i].end())
            out.push_back (list[i].id);

    return out;
}

bool KeyMap::isDefault (const std::string& actionId) const
{
    const auto& list = actions();

    for (std::size_t i = 0; i < list.size(); ++i)
        if (actionId == list[i].id)
            return chords[i] == defaultChords (i);

    return true;
}

std::string KeyMap::overridesJson() const
{
    std::string out = "{\n";
    const auto& list = actions();
    bool first = true;

    for (std::size_t i = 0; i < list.size(); ++i)
    {
        if (chords[i] == defaultChords (i))
            continue;

        out += first ? "  \"$keymap\": \"" + std::to_string (fileVersion) + "\",\n" : ",\n";
        first = false;
        out += "  \"" + std::string (list[i].id) + "\": [";

        for (std::size_t k = 0; k < chords[i].size(); ++k)
            out += (k > 0 ? ", \"" : "\"") + toString (chords[i][k]) + "\"";

        out += "]";
    }

    return out + (first ? "}\n" : "\n}\n");
}

// --- the F1 shortcut sheet (issue #327, round 190sj) ------------------------------------------------------------------

namespace sheet
{
const std::vector<Row>& rows()
{
    using S = Section;
    static const std::vector<Row> list {
        { S::general, "", { "transport.playStop" }, TR_NOOP ("Play / stop (back to where playback started)") },
        { S::general, "", { "transport.pause" }, TR_NOOP ("Play / pause") },
        { S::general, "", { "edit.undo", "edit.redo" }, TR_NOOP ("Undo / redo") },
        { S::general, "", { "file.new", "file.open" }, TR_NOOP ("New project / open") },
        { S::general, "", { "file.save", "file.saveAs" }, TR_NOOP ("Save / save as") },
        { S::general, "", { "file.exportWav" }, TR_NOOP ("Export a Wave file") }, // (round 190xt: FL's Ctrl+R)
        { S::general, "", { "panel.maximisePlaylist" }, TR_NOOP ("Maximize or restore the Playlist") },
        { S::general, "", { "transport.toggleMode" }, TR_NOOP ("Pattern / song mode") },
        { S::general, "", { "view.typingPiano" }, TR_NOOP ("Typing keyboard to piano on/off") },
        { S::general, "Z..M  Q..P", {}, TR_NOOP ("PC keyboard as a piano (selected channels)"), true },
        { S::general, "", { "pattern.next", "pattern.previous" }, TR_NOOP ("Next / previous pattern") },
        { S::general, "", { "pattern.insert" }, TR_NOOP ("Insert an empty pattern before the current one") },

        { S::workspace, TR_NOOP ("Drag a panel title"), {}, TR_NOOP ("Move (snaps; Alt: free)") },
        { S::workspace, TR_NOOP ("Double-click a title"), {}, TR_NOOP ("Maximize / restore") },
        { S::workspace, TR_NOOP ("Title buttons"), {}, TR_NOOP ("Detach into a window, maximize, close") },
        { S::workspace, TR_NOOP ("View menu"), {}, TR_NOOP ("Reset, save and load layouts") },

        { S::channelRackMixer, TR_NOOP ("Click the name"), {}, TR_NOOP ("Open/close the editor (Alt keeps others open)") },
        { S::channelRackMixer, TR_NOOP ("Ctrl+click the name"), {}, TR_NOOP ("Audition the channel") },
        { S::channelRackMixer, TR_NOOP ("Selector"), { "rack.selectPrevious", "rack.selectNext" }, TR_NOOP ("Select (Ctrl: add, Shift: range)") },
        { S::channelRackMixer, "", { "rack.moveUp", "rack.moveDown" }, TR_NOOP ("Move the selected channels") },
        { S::channelRackMixer, "", { "rack.clone", "rack.deleteSelected" }, TR_NOOP ("Clone / delete the selected channels") },
        { S::channelRackMixer, "", { "rack.sendToInserts" }, TR_NOOP ("Route to free mixer track") },
        { S::channelRackMixer, "",
          { "rack.mute1", "rack.mute2", "rack.mute3", "rack.mute4", "rack.mute5", "rack.mute6", "rack.mute7", "rack.mute8", "rack.mute9", "rack.mute10",
            "rack.solo1", "rack.solo2", "rack.solo3", "rack.solo4", "rack.solo5", "rack.solo6", "rack.solo7", "rack.solo8", "rack.solo9", "rack.solo10" },
          TR_NOOP ("Mute / solo channels 1-10 (typing piano off)") },
        { S::channelRackMixer, TR_NOOP ("Knobs and faders"), {}, TR_NOOP ("Drag (Ctrl: fine), wheel, Alt+click or middle-click resets") },
        { S::channelRackMixer, TR_NOOP ("Right-click a knob/fader"), {}, TR_NOOP ("Type value, reset, automation, MIDI link") },
        { S::channelRackMixer, TR_NOOP ("Right-click Pattern / Song"), {}, TR_NOOP ("Show the Channel Rack / Playlist") },
        { S::channelRackMixer, TR_NOOP ("Double-click Stop"), {}, TR_NOOP ("All notes off") },

        { S::pianoRoll, TR_NOOP ("Click"), {}, TR_NOOP ("Create a note (or chord, via the selector)") },
        { S::pianoRoll, TR_NOOP ("Drag"), {}, TR_NOOP ("Move; the right edge changes the length") },
        { S::pianoRoll, TR_NOOP ("Right-click"), {}, TR_NOOP ("Delete") },
        { S::pianoRoll, TR_NOOP ("Ctrl+drag"), {}, TR_NOOP ("Select (Ctrl+click adds to the selection)") },
        { S::pianoRoll, TR_NOOP ("Shift+drag"), {}, TR_NOOP ("Copy") },
        { S::pianoRoll, "", { "pianoRoll.selectAll", "pianoRoll.copy", "pianoRoll.cut", "pianoRoll.paste" }, TR_NOOP ("Select all, copy, cut, paste") },
        { S::pianoRoll, "", { "pianoRoll.duplicate", "pianoRoll.quickQuantize" }, TR_NOOP ("Duplicate / quantize") },
        { S::pianoRoll, "", { "pianoRoll.muteNotes", "pianoRoll.unmuteNotes" }, TR_NOOP ("Mute / unmute") },
        { S::pianoRoll, "", { "pianoRoll.portamento", "pianoRoll.deselect" }, TR_NOOP ("Portamento / deselect") },
        { S::pianoRoll, "", { "pianoRoll.transposeUp", "pianoRoll.transposeDown", "pianoRoll.shiftLeft", "pianoRoll.shiftRight" },
          TR_NOOP ("Transpose a semitone / move by the grid") },
        { S::pianoRoll, "", { "pianoRoll.octaveUp", "pianoRoll.octaveDown" }, TR_NOOP ("Transpose an octave") },
        { S::pianoRoll, TR_NOOP ("Alt / Ctrl+wheel"), {}, TR_NOOP ("Disable snap / zoom") },

        { S::playlist, TR_NOOP ("Click"), {}, TR_NOOP ("Paint the current pattern") },
        { S::playlist, TR_NOOP ("Drag on the ruler"), {}, TR_NOOP ("Set the loop (right-click clears)") },
        { S::playlist, TR_NOOP ("Right-click a clip name"), {}, TR_NOOP ("Split, make unique...") },
        { S::playlist, TR_NOOP ("Track LED"), {}, TR_NOOP ("Mute the track") },
        { S::playlist, TR_NOOP ("Drag a track header"), { "playlist.moveTrackUp", "playlist.moveTrackDown" }, TR_NOOP ("Move the track (also with the keys)") }, // (round 190tp)
        { S::playlist, "", { "playlist.selectAll", "playlist.copy", "playlist.cut", "playlist.paste", "playlist.duplicate" }, TR_NOOP ("Edit and duplicate") },
        // round 190y9: FL's Shift+Alt+wheel nudge (FL 2026 checked live: the selected clips move, wheel down = later; with
        // nothing selected the content of the clip under the mouse shifts; Shift+wheel too while Edit › "Nudge clips with
        // mouse wheel" is on)
        { S::playlist, TR_NOOP ("Shift+Alt+wheel"), {}, TR_NOOP ("Nudge the selected clips, or the content of the clip under the mouse") },
    };
    return list;
}

const char* sectionTitle (Section section)
{
    switch (section)
    {
        case Section::general: return TR_NOOP ("General");
        case Section::workspace: return TR_NOOP ("Workspace");
        case Section::channelRackMixer: return TR_NOOP ("Channel Rack and Mixer");
        case Section::pianoRoll: return "Piano roll";
        case Section::playlist: return "Playlist";
    }
    return "";
}

Context sectionContext (Section section)
{
    switch (section)
    {
        case Section::channelRackMixer: return Context::channelRack;
        case Section::pianoRoll: return Context::pianoRoll;
        case Section::playlist: return Context::playlist;
        case Section::general:
        case Section::workspace: break;
    }
    return Context::global;
}

namespace
{
    // Pattern layout with FL's File keys, Ctrl+N still Save new version's
    bool newIsSaveVersion (const KeyMap& map)
    {
        return map.flFileKeys() && map.chordsFor ("file.saveNewVersion") == map.defaultsFor ("file.saveNewVersion");
    }

    // the panels where the row's (global) action's first key runs another action
    bool keyTakenInEditors (const Row& row, const KeyMap& map)
    {
        if (row.actions.size() != 1 || row.actions.front() != "view.typingPiano")
            return false;
        const auto& keys = map.chordsFor (row.actions.front());
        if (keys.empty())
            return false;
        for (const auto c : { Context::playlist, Context::pianoRoll })
            if (const auto other = map.find (keys.front(), c, false); ! other.empty() && other != row.actions.front())
                return true;
        return false;
    }
}

std::vector<std::string> shownActions (const Row& row, const KeyMap& map)
{
    auto out = row.actions;
    if (newIsSaveVersion (map))
        for (auto& id : out)
            if (id == "file.new")
                id = "file.saveNewVersion";
    return out;
}

const char* description (const Row& row, const KeyMap& map)
{
    if (newIsSaveVersion (map) && std::find (row.actions.begin(), row.actions.end(), "file.new") != row.actions.end())
        return TR_NOOP ("Save new version / open");
    // FL 2026 (REA 168t2, measured): with the Playlist (or the Piano roll) focused, Ctrl+T adds an "Auto" time marker
    if (keyTakenInEditors (row, map))
        return TR_NOOP ("Typing keyboard to piano on/off (with the Playlist or Piano roll focused: a time marker, as in FL)");
    return row.description;
}

std::string keysText (const Row& row, const KeyMap& map, modmap::Os os, const std::string* gesture)
{
    // each action's first key, grouped by modifiers in order of appearance
    struct Group
    {
        std::uint8_t mods;
        std::vector<std::string> names;
    };
    std::vector<Group> groups;
    for (const auto& id : shownActions (row, map))
    {
        const auto& keys = map.chordsFor (id);
        if (keys.empty())
            continue;
        const auto& c = keys.front();
        auto name = keytext::keyName (c.key, os);
        auto it = std::find_if (groups.begin(), groups.end(), [&c] (const Group& g) { return g.mods == c.mods; });
        if (it == groups.end())
        {
            groups.push_back ({ c.mods, {} });
            it = groups.end() - 1;
        }
        it->names.push_back (name);
    }

    // the gesture with the platform's names (issue #393: macOS's ⌘ / ⌥, core/KeyText.h)
    std::string out = keytext::platformText (row.gesture, gesture != nullptr ? *gesture : std::string (row.gesture), os);
    for (const auto& g : groups)
    {
        // the modifiers as the platform writes them ("Ctrl+"; macOS "⌘")
        auto prefix = keytext::chordLabel (Chord { 'X', g.mods }, os);
        prefix.pop_back(); // ("Ctrl+X" -> "Ctrl+", "⌘X" -> "⌘")
        std::string keys;
        if (g.names.size() >= 4 && std::all_of (g.names.begin(), g.names.end(), [] (const std::string& n) { return n.size() == 1 && n[0] >= '0' && n[0] <= '9'; }))
            keys = g.names.front() + ".." + g.names.back(); // ("1..0")
        else
        {
            // a word the names share ("Numpad +", "Numpad -"): once
            std::string common;
            if (const auto space = g.names.front().find (' '); space != std::string::npos && g.names.size() > 1)
            {
                common = g.names.front().substr (0, space + 1);
                for (const auto& n : g.names)
                    if (n.compare (0, common.size(), common) != 0)
                        common.clear();
            }
            for (std::size_t i = 0; i < g.names.size(); ++i)
                keys += (i == 0 ? g.names[i] : "/" + g.names[i].substr (common.size()));
        }
        out += (out.empty() ? "" : " / ") + prefix + keys;
    }
    return out;
}
} // namespace sheet

} // namespace lynx::keys
