#pragma once

// Settings › "LYNX extras" (round 190am, decision D7): the list of LYNX's own improvements, each with a switch and one
// line of explanation on the page. Until 0.1.31 every one was off by default; since round 190qk (the owner's policy of
// 2026-11-23) the ones that only change the look are on, and core/ExtrasDefaults.h says which are on and how an existing
// profile follows a default (the page's "FL-exact" and "Recommended" buttons use it too).
//
// This is only the list: every switch reads and writes the preference the feature already has (the same variable and
// the same settings key as its menu item or Settings page), so there is no second place where the state lives. Every
// LYNX extra with its own switch elsewhere belongs here, on or off by default; add it when it lands.
//
// No JUCE: tested in tests/Extras190amTests.inc. The texts are English keys (TR_NOOP), translated by the page.

#include <iterator>
#include <string_view>

#ifndef TR_NOOP
 #define TR_NOOP(text) text // marks a literal for translation (tools/i18n_keys.py scans core too)
#endif

namespace lynx::extras
{
struct Item
{
    std::string_view id;        // what the page asks the app to read or switch
    std::string_view section;   // the page's group
    std::string_view title;     // the switch's caption: the same text as the feature's own menu item or check box
    std::string_view note;      // one line: what it does, and where else the switch is
    std::string_view settingsKey; // where the preference is kept ("file:key"), for the tests and the docs
};

inline constexpr Item items[] = {
    { "mixer.loudness", TR_NOOP ("Mixer"), TR_NOOP ("Loudness meter beside the Master (LYNX)"),
      TR_NOOP ("Short-term and integrated loudness (LUFS) and the true peak of the Master's output, with a Reset button. Also in the Mixer menu."),
      "ui-options.txt:mixerLoudness" },
    // round 190y1 (pro audit C34, the owner's decision): the Simple layout's own switch for the same panel, on by default
    // (Simple is not FL: nothing an FL user knows changes; the Pattern and Clip-launch layouts keep the switch above)
    { "mixer.loudnessSimple", TR_NOOP ("Mixer"), TR_NOOP ("Loudness meter beside the Master in the Simple layout (LYNX)"),
      TR_NOOP ("The same loudness panel beside the Master while the Simple layout is shown: on by default there. Also in the Mixer menu, which switches the panel of the layout shown."),
      "ui-options.txt:mixerLoudnessSimple" },
    // round 190y1 (pro audit C35, the owner's decision): off by default (it widens the Master's dock; FL has no such meter)
    { "mixer.phase", TR_NOOP ("Mixer"), TR_NOOP ("Phase meter beside the Master (LYNX)"),
      TR_NOOP ("The stereo correlation of the Master's output, from -1 to +1 (a number and a bar), and a goniometer, which the button under it hides. Measured only while it shows. Also in the Mixer menu."),
      "ui-options.txt:mixerPhase" },
    { "mixer.stripInserts", TR_NOOP ("Mixer"), TR_NOOP ("Insert effects on the strips (LYNX)"),
      TR_NOOP ("Each Mixer strip lists its insert's effects under its header: click one to open it, its dot to bypass it, drag to reorder or onto another strip (Ctrl: a copy), right-click for the slot menu. Also in the Mixer menu."),
      "ui-options.txt:mixerStripInserts" },
    { "mixer.usedOnly", TR_NOOP ("Mixer"), TR_NOOP ("Show only used inserts"),
      TR_NOOP ("Hides the inserts nothing uses. The Master, the selected insert and any insert that receives audio always stay. Also in the Mixer menu."),
      "ui-options.txt:mixerUsedOnly" },
    { "mixer.keepLostLinks", TR_NOOP ("Mixer"), TR_NOOP ("Keep links to deleted inserts, greyed (LYNX)"),
      TR_NOOP ("Deleting an insert keeps the links that went into it, greyed, so they can be connected again. Also in the Mixer menu."),
      "ui-options.txt:mixerKeepLostLinks" },
    { "mixer.followPlaylist", TR_NOOP ("Mixer"), TR_NOOP ("Mixer groups follow the Playlist (LYNX)"),
      TR_NOOP ("The mixer's groups mirror the Playlist's track groups after every change. Also in the Mixer menu."),
      "ui-options.txt:mixerFollowPlaylist" },
    // round 190qh (D2-VF5, D2-MX3; listed in rollup 0.1.32 step 2, on by default: owner 2026-11-23, visual only): FL 2026
    // shows a strip's peak in the hint bar only and has no correlation meter
    { "mixer.peakValues", TR_NOOP ("Mixer"), TR_NOOP ("Peak values under meters (LYNX)"),
      TR_NOOP ("Each Mixer strip shows its highest peak since a reset, in dBFS, in a box under its meter: a click resets it, Alt+click resets every one. The meters get a little shorter. FL Studio has no such box: switch this off for FL's look. Also in the Mixer menu › View."),
      "ui-options.txt:mixerPeakValues" },
    { "mixer.correlation", TR_NOOP ("Mixer"), TR_NOOP ("Correlation bars (LYNX)"),
      TR_NOOP ("A thin bar under each Mixer strip's meter shows the stereo correlation of its output, from −1 to +1 (green to the right, red to the left), measured only while the bars show. FL Studio has no such bar: switch this off for FL's look. Also in the Mixer menu › View."),
      "ui-options.txt:mixerCorrelation" },
    { "playlist.automationLanes", TR_NOOP ("Playlist"), TR_NOOP ("Automation lanes"),
      TR_NOOP ("Automation can sit in lanes under a Playlist track; automation clips keep working as before. Also in the Playlist menu."),
      "ui-options.txt:automationLanes" },
    // round 190iu (issue #186): REAPER's track-panel wheel; FL and Live scroll with the wheel everywhere
    { "playlist.wheelZones", TR_NOOP ("Playlist"), TR_NOOP ("Wheel: scroll over the track headers, zoom over the arrangement"),
      TR_NOOP ("The plain mouse wheel scrolls the tracks over the track headers and zooms the time line over the clips; Ctrl+wheel does the other one. Also in the Playlist menu, and in the Clip-launch layout's arrangement."),
      "ui-options.txt:wheelZones" },
    // round 190iu (issue #191.2): FL takes MIDI files on the Channel rack and the Piano roll; Live in its arrangement
    { "playlist.midiDrop", TR_NOOP ("Playlist"), TR_NOOP ("MIDI files dropped on the Playlist become pattern clips"),
      TR_NOOP ("A .mid file from the Browser, the file manager or a plugin dropped on a track becomes a new pattern there: on an instrument track its notes go to the track's channel, elsewhere each MIDI track gets a new channel. The Clip-launch layout always takes them. Also in the Playlist menu."),
      "ui-options.txt:midiDrop" },
    { "project.linkTracks", TR_NOOP ("Playlist"), TR_NOOP ("Link Playlist tracks to mixer tracks in new projects"),
      TR_NOOP ("New projects start with every Playlist track that holds clips linked to a mixer track (Track N to insert N when that leaves the sound unchanged); linked track headers show mute, solo, volume and pan. Also on the Settings › Project page, with the switch for the open project."),
      "ui-options.txt:newLinkTracks" },
    { "playlist.trackInserts", TR_NOOP ("Playlist"), TR_NOOP ("Show insert effects on linked tracks"),
      TR_NOOP ("While Playlist tracks are linked to mixer tracks, each linked track header lists its mixer track's effects: click one to open it, its dot to bypass it, drag to reorder or onto another track. Also in Playlist › Edit."),
      "ui-options.txt:trackInserts" },
    // round 190jq (issue #164): FL's header column has a fixed width
    { "playlist.headerWidth", TR_NOOP ("Playlist"), TR_NOOP ("Drag the track header column's right edge to widen it"),
      TR_NOOP ("FL keeps the track header column at a fixed width. With this on, drag the column's right edge to make the headers wider (a double click there goes back to FL's width); the width is kept for every project. Also in the Playlist menu."),
      "ui-options.txt:headerWidthDrag" },
    // round 190jq (issue #191): FL's Pencil places the last pattern or clip with a single click
    { "playlist.pointerClick", TR_NOOP ("Playlist"), TR_NOOP ("Pointer click switch in the Playlist toolbar"),
      TR_NOOP ("A switch beside Stretch: while it is lit, a click on an empty spot with the Pencil or the Brush deselects and moves the song position there, a drag draws a selection box (as FL's Select tool), and a double click places the clip. Also in the Playlist menu."),
      "ui-options.txt:pointerClickButton" },
    // round 190jq (issue #191.3): FL draws automation clips on tracks of their own; Live draws lanes under each track
    { "playlist.clipLanes", TR_NOOP ("Playlist"), TR_NOOP ("Automation clips as lanes under their tracks"),
      TR_NOOP ("A track that holds only automation clips of one instrument (or of a linked mixer track) is drawn right under that instrument's track, as a lane that folds with the track's arrow; the clips stay clips on their own tracks. On by default in the Clip-launch layout, as Live's lanes. Also in the Playlist menu."),
      "ui-options.txt:clipLanesPattern" },
    // round 190oo (design review CS O-2): Live's new set has a full mixer strip on every track
    { "project.clipLaunchStrips", TR_NOOP ("Playlist"), TR_NOOP ("New Clip-launch projects: a mixer track for every track"),
      TR_NOOP ("A new project made in the Clip-launch layout links Track N to mixer track N, so every column of the Session mixer shows its strip, as a new Live set does. Only empty new projects; nothing is routed differently. Also in the Mixer menu › New projects."),
      "ui-options.txt:newClipLaunchStrips" },
    // round 190iu (issue #191.5): FL's instrument tracks, every instrument on one, the Channel rack hidden
    // round 190oq (issue #246): the rack is hidden when the mode comes on but opens again (F6), as FL keeps an instrument
    // track's channel in its rack
    { "layout.trackOnly", TR_NOOP ("Playlist"), TR_NOOP ("Track-only mode (1 track = 1 instrument, the Channel rack hidden)"),
      TR_NOOP ("In the Pattern layout every instrument you add gets its own instrument track, whose pencil places that instrument's own pattern. The Channel rack is hidden when the mode comes on; F6 still opens it, listing the same instruments, each playing through its track's mixer track. Also in View › Layout."),
      "ui-options.txt:trackOnly" },
    // PR #344 (FKHR26; FL 2026 checked in round 190so: FL follows "Edit patterns in", default Automatic)
    { "playlist.alwaysPianoRoll", TR_NOOP ("Playlist"), TR_NOOP ("Pattern clips always open the Piano Roll"),
      TR_NOOP ("Double-clicking a pattern clip or a Picker pattern always opens the Piano roll, empty or not, instead of following \"Edit patterns in\" (General page), whose Automatic opens the Channel rack for a pattern without notes, as FL Studio does. Alt+double-click on a clip still opens the Channel rack. Its only switch is here."),
      "ui-options.txt:alwaysPianoRoll" },
    { "pianoRoll.songBarsRuler", TR_NOOP ("Piano Roll"), TR_NOOP ("Ruler: song bars (LYNX)"),
      TR_NOOP ("The Piano roll's ruler shows the bar numbers of the place in the song where the pattern plays. Also in the Piano roll's View menu."),
      "ui-options.txt:prSongBars" },
    // PR #384 (DERALKERAL; round 190up: FL 2026 checked live, raw/f04-f21: Shift with the Draw tool adds a note in
    // stretch mode or drags a copy, Shift+click / Shift+box with the Select tool toggles)
    { "pianoRoll.shiftSelectsInDraw", TR_NOOP ("Piano Roll"), TR_NOOP ("Shift selects with the Draw tool too, and only adds (LYNX)"),
      TR_NOOP ("In the Piano roll, Shift is a selection key with the Draw tool as with the Select tool (Shift+drag draws a selection box, Shift+click selects a note), and Shift+click or a Shift box only adds notes to the selection; Ctrl+Shift+click still takes a note out. Off, as in FL Studio: Shift with the Draw tool adds a note in stretch mode or drags a copy, and Shift with the Select tool adds a note or takes it out. Also in the Piano roll's View menu."),
      "ui-options.txt:prShiftSelectInDraw" },
    // round 190on (research190oe P10): FL's event editor shows one lane; Live 12's clip editor several
    { "pianoRoll.stackedLanes", TR_NOOP ("Piano Roll"), TR_NOOP ("Stacked controller lanes (LYNX)"),
      TR_NOOP ("A \"+\" beside the event lane's chooser adds lanes above it (up to five in all: velocity, pan, mod X, any pattern event lane...), each with its own chooser and \"×\"; drag the line between two lanes to share their height. Always offered in the Clip-launch layout. Also in the Piano roll's View menu."),
      "ui-options.txt:prStackedLanesExtra" },
    // round 190iu (issue #191.1): FL's tool keys only select a tool
    { "editing.tempTools", TR_NOOP ("Editing"), TR_NOOP ("Hold a tool key for a temporary tool"),
      TR_NOOP ("In the Playlist and the Piano roll, holding a tool's key (C for the Knife, D for the Eraser...) uses that tool until the key is let go; a quick tap still picks the tool. Also in the Playlist menu."),
      "ui-options.txt:tempTools" },
    { "general.hoverValues", TR_NOOP ("Editing"), TR_NOOP ("Show a control's value next to the mouse when hovering over it (LYNX)"),
      TR_NOOP ("The value of the knob or fader under the mouse shows beside the cursor, not only in the hint bar. Also on the General page."),
      "ui-options.txt:hoverValues" },
    // issue #25 (the owner's choice, round 168k): FL plays a pattern clip stretched past its pattern once and is silent after;
    // on by default since then (round 190qk: listed here, so Settings › LYNX extras' "FL-exact" turns it off too)
    { "general.stretchedClipsLoop", TR_NOOP ("Editing"), TR_NOOP ("Stretched pattern clips loop their pattern (LYNX)"),
      TR_NOOP ("A pattern clip made longer than its pattern plays the pattern again until the clip ends; FL Studio plays it once and is silent after it. On by default. Also on the General page."),
      "ui-options.txt:stretchedClipsLoop" },
    // round 190lo: the polyphonic note editor's clips with edits get their notes' masks built on a background thread at open
    { "polyEdit.prepareOnOpen", TR_NOOP ("Editing"), TR_NOOP ("Prepare edited clips when a project opens (LYNX)"),
      TR_NOOP ("When a project opens, the audio clips whose notes were edited in Edit notes (polyphonic) are prepared in the background, so the editor opens ready to play a dragged note. Also in that editor's Options menu."),
      "ui-options.txt:polyPrepareOnOpen" },
    // round 190jz (issue #195): REAPER's key for FL's Home; FL leaves plain W free in its main windows
    { "transport.wToStart", TR_NOOP ("Transport"), TR_NOOP ("W moves the playback marker to the start (as Home)"),
      TR_NOOP ("The REAPER key for going back to the start of the song or pattern, beside FL's Home; the typing keyboard keeps W while it is on. Also in the Stop button's right-click menu."),
      "ui-options.txt:wToStart" },
    // round 190kx: BandLab fits its loops to the project's tempo and key; on by default in the Simple layout only
    { "simple.loopDetect", TR_NOOP ("Simple workflow"), TR_NOOP ("Dropped loops take the tempo and key found in their audio"),
      TR_NOOP ("In the Simple layout a loop whose file and name don't say its tempo or key is analysed when it is dropped: a loop of whole beats keeps the project's tempo and a key it finds follows the project key, as BandLab's loops do. On by default. Also in the Browser options menu of the Simple layout."),
      "ui-options.txt:simpleLoopDetect" },
    // round 190oo (design review 2, O-4 / CS-28): BandLab names the project above its transport
    { "simple.projectName", TR_NOOP ("Simple workflow"), TR_NOOP ("Project name at the top (BandLab)"),
      TR_NOOP ("In the Simple layout the project's name shows centered at the top of the window, over the transport, as BandLab shows it. Also in the View menu of the Simple layout."),
      "ui-options.txt:simpleProjectName" },
    // round 190pm (research190oe P23): a tablet or a touch screen (FL Studio Mobile and BandLab by finger, interpreted)
    // round 190qu (Discord 11-24, sidthenugget): the drop strip is for an empty project; once there are tracks it goes
    // (round 190uq, Discord 12-03: its round + stays under the last track)
    // (round 190yi, notes B38: #455 (round 190wm) took "+ Add track" out of the title bar; the note no longer names it)
    { "simple.dropStrip", TR_NOOP ("Simple workflow"), TR_NOOP ("Show the drop strip under the tracks when the project has tracks"),
      TR_NOOP ("The Simple layout shows the \"Drop a loop, audio or MIDI file here\" strip under the tracks only while the project is empty; on, it stays under the tracks. Files can be dropped under the tracks either way, and the round + under the tracks adds a track. Also in the Playlist menu of the Simple layout."),
      "ui-options.txt:simpleDropStrip" },
    // round 190wm (issue #467, audio2000): off = BandLab's pill with the chain preset's name (round 190ld DS-13)
    { "simple.fxCount", TR_NOOP ("Simple workflow"), TR_NOOP ("FX button shows the effect count, not the preset name"),
      TR_NOOP ("In the Simple layout a track with an effects chain preset keeps the plain \"FX n\" button with its effect count, as the other tracks, so the volume line keeps its width. Off, as in BandLab: a colored \"Fx <preset name>\" pill. Its only switch is here."),
      "ui-options.txt:simpleFxCount" },
    // round 190yl (audit C-simpleDock 18b4fd): off by default (an instrument track showed six tabs); add, never remove
    { "simple.trackerTab", TR_NOOP ("Simple workflow"), TR_NOOP ("Tracker tab in the track dock (LYNX)"),
      TR_NOOP ("An instrument track's dock in the Simple layout shows a Tracker tab: its notes as rows typed from the keyboard. Off, the dock keeps Instrument, Keyboard, Editor and Effects; the Tracker window stays in the Pattern layout. Its only switch is here."),
      "ui-options.txt:simpleTrackerTab" },
    { "simple.touchMode", TR_NOOP ("Simple workflow"), TR_NOOP ("Touch mode"),
      TR_NOOP ("For a touch screen: in the Simple layout the controls are finger-sized, two fingers scroll the timeline and the editor and a pinch zooms them, and a long press on a knob opens a value pop-up with - and +. In every layout a long press opens the menu of what is under the finger. A mouse works as before. Suggested once when a finger is first used. Also in the View menu of the Simple layout."),
      "ui-options.txt:touchMode" },
    // issues #488 / #489 (round 190xm, core/PlaylistMouseExtras.h): BandLab's track list; on by default (the Simple layout
    // only, no FL gesture there)
    { "simple.wheelByTrack", TR_NOOP ("Simple workflow"), TR_NOOP ("The mouse wheel scrolls one track at a time"),
      TR_NOOP ("In the Simple layout each notch of the mouse wheel scrolls the Playlist by exactly one track, whatever the tracks' heights, so a track's top always lines up with the top of the pane. Off: the wheel scrolls freely by a fixed distance. A trackpad always scrolls freely. Its only switch is here."),
      "ui-options.txt:simpleWheelByTrack" },
    // round 190yv (190vp owner question B-Q2, FL Studio Mobile 5.0's paste preview; core/PastePreview.h)
    { "simple.pastePreview", TR_NOOP ("Simple workflow"), TR_NOOP ("Paste shows where the clips land first"),
      TR_NOOP ("In the Simple layout Ctrl+V first shows a ghost of the copied clips that follows the mouse along the timeline, as FL Studio Mobile does; a click drops them there, Enter drops them where the ghost is and Esc cancels. The clips keep their tracks. Off: Ctrl+V pastes at once at the playhead. The Pattern layout keeps FL Studio's paste. Its only switch is here."),
      "ui-options.txt:pastePreview" },
    { "record.lastLoopPassPlays", TR_NOOP ("Recording"), TR_NOOP ("After loop recording, only the last pass plays"),
      TR_NOOP ("The earlier passes stay under it, muted, to pick from. Also in the recording options menu."),
      "ui-options.txt:recordLastPassPlays" },
    { "detail.windowKey", TR_NOOP ("Device view"), TR_NOOP ("W shows or hides the selected device's window"),
      TR_NOOP ("A key for the selected device's own window. Also in the Device view's options menu."),
      "ui-options.txt:detailExtraWindowKey" },
    { "detail.selectInMixer", TR_NOOP ("Device view"), TR_NOOP ("Selecting a device selects its insert in the Mixer"),
      TR_NOOP ("The Mixer follows the device picked in the Device view. Also in the Device view's options menu."),
      "ui-options.txt:detailExtraSelectInMixer" },
    // round 190ng (issue #217): FL 2026 closes the focused window on Esc; the one LYNX extra that is on by default as FL is
    { "general.escCloses", TR_NOOP ("Windows"), TR_NOOP ("Esc closes the focused window"),
      TR_NOOP ("As in FL Studio, on by default: Esc closes the focused Playlist, Channel rack, Piano roll or Mixer (Pattern layout) and plugin and tool windows. While the Playlist or the Piano roll has a selection, the first Esc clears it. Off: Esc leaves the windows open. Also on the General page."),
      "ui-options.txt:escClosesWindows" },
    // round 190td (owner decision D1): FL 2026 closes the Playlist / Piano roll on Esc and keeps the selection
    { "general.escClearsSelection", TR_NOOP ("Windows"), TR_NOOP ("Esc clears the selection first"),
      TR_NOOP ("On by default: while the Playlist or the Piano roll has a selection, the first Esc clears it and the next one closes the window. Off, as in FL Studio: Esc closes the window at once and the selection stays. Its only switch is here."),
      "ui-options.txt:escClearsSelection" },
    // round 190nq (issue #227): FL keeps the song position when the Select tool clicks the ruler; this makes every tool scrub
    { "playlist.rulerSeeksAnyTool", TR_NOOP ("Playlist"), TR_NOOP ("A click on the ruler moves the song position with every tool"),
      TR_NOOP ("In FL Studio a click on the Playlist's or Piano roll's ruler with the Select or Zoom tool selects or zooms a time range and leaves the song position. On: those tools move the song position too, like the others; Ctrl+drag, a double-click drag or a right drag still select a range. Off by default. Also in the Playlist ruler's right-click menu. With it on, a Ctrl+click on the ruler without dragging also moves the song position, in both editors, with any tool. Also in the Piano roll's View menu."),
      "ui-options.txt:rulerSeeksAnyTool" },
    // round 190ol (research190oe P1, owner decision O-1): the Pattern layout's Sections lane (the Simple layout shows it once
    // the song has a section; the Clip-launch layout has none)
    { "playlist.sectionsLane", TR_NOOP ("Playlist"), TR_NOOP ("Sections lane"),
      TR_NOOP ("A lane under the Playlist's ruler with named song sections (Intro, Verse, Chorus...): drag one to move it with every clip, automation and marker under it, Ctrl+drag to copy it, drop it onto another to swap them. FL Studio has only time markers; an .flp export writes a marker at each section's start. Also in the Playlist menu › View."),
      "ui-options.txt:sectionsLane" },
    // round 190pf (research190oe P13): Cubase's / Logic's / Studio Pro's chord track (FL and Live have none)
    { "playlist.chordLane", TR_NOOP ("Playlist"), TR_NOOP ("Chord lane"),
      TR_NOOP ("A lane under the Playlist's ruler with the song's chords: draw them, pick them from the key's degree chords or detect them from the notes or an audio clip; channels can follow them while the song plays, and the Chord pad can play them. FL Studio has no chord track; an .flp export writes a marker at each chord's start. Also in the Playlist menu › View."),
      "ui-options.txt:chordLane" },
    { "pianoRoll.chordHighlight", TR_NOOP ("Piano Roll"), TR_NOOP ("Highlight the Chord lane's chord (LYNX)"),
      TR_NOOP ("The Piano roll's rows light the notes of the Chord lane's chord at the song position instead of the scale, and switch as the song plays. Also in the Piano roll's View menu."),
      "ui-options.txt:prChordHighlight" },
    // round 190oo (design review O-1, issue #230): FL 2026 draws only the fade curve; Live (and #230's picture) shade
    { "playlist.shadeFadedAudio", TR_NOOP ("Playlist"), TR_NOOP ("Shade faded audio (LYNX)"),
      TR_NOOP ("The Pattern layout also darkens the part of an audio clip that a fade takes away, as the Clip-launch layout and Live do; FL Studio draws only the fade curve. Also in Playlist › View."),
      "ui-options.txt:shadeFadedAudio" },
    // PR #267 (round 190qj, on by default: owner 2026-11-23): FL 2026 marks a selected track with a strip at its lane's start only
    { "playlist.dimUnselectedTracks", TR_NOOP ("Playlist"), TR_NOOP ("Dim unselected tracks (LYNX)"),
      TR_NOOP ("In the Pattern layout, while Playlist tracks are selected, the other tracks' rows step back under a light dark veil, so the selection is where the eye goes. FL Studio doesn't dim them: switch this off for FL's look. Also in Playlist › View."),
      "ui-options.txt:dimUnselectedTracks" },
    // PR #268 (round 190qm; on by default in 0.1.32, off since issue #360, round 190ti): FL 2026 greys a switched-off
    // track's clips and header only (live checks 190qm and 190ti: also every track a solo switches off)
    { "playlist.darkenMutedTracks", TR_NOOP ("Playlist"), TR_NOOP ("Darken switched-off tracks (LYNX)"),
      TR_NOOP ("In the Pattern layout, a Playlist track switched off (its LED dark) also steps back as a whole row: its lane and clips go under a dark veil. FL Studio greys only the track's clips and header: switch this off for FL's look. Also in Playlist › View."),
      "ui-options.txt:darkenMutedTracks" },
    // round 190rs (G-01, queue item 92; on by default: text only, the owner's 2026-11-23 rule): FL's hint shows the name only
    { "playlist.routingHints", TR_NOOP ("Playlist"), TR_NOOP ("Routing hints (LYNX)"),
      TR_NOOP ("A Playlist track holds clips only: each clip plays through its channels' mixer inserts. Pointing at a track header that has no instrument or audio link says where its clips are heard, for example \"plays Kick → insert 1\". FL Studio shows only the track's name: switch this off for FL's hint. Its only switch is here."),
      "ui-options.txt:routingHints" },
    // round 190oo (CS O-3): Live folds a track's automation lanes; LYNX's Clip-launch arrangement shows them open
    { "playlist.clipLanesFolded", TR_NOOP ("Playlist"), TR_NOOP ("Automation lanes start folded when a project opens (Clip-launch layout)"),
      TR_NOOP ("As in Live, a project opened or imported shows its tracks' automation lanes folded the first time the Clip-launch arrangement shows it; each track's lane arrow unfolds them. Also in the Playlist menu of the Clip-launch layout."),
      "ui-options.txt:clipLanesFoldedLive" },
    // round 190oo (O-5): Live 12's scale switch, root and mode instead of the one key box
    { "controlBar.liveScale", TR_NOOP ("Clip-launch workflow"), TR_NOOP ("Live's scale control: switch, root and mode (LYNX)"),
      TR_NOOP ("The Clip-launch control bar shows Live's three scale controls instead of the one key box: the scale switch turns the project key on or off, the root and the mode choose it, and both stay dimmed while the switch is off. A right-click still opens the Key menu. Also in the Key menu of the Clip-launch layout."),
      "ui-options.txt:liveScaleControl" },
    // round 190op (research190oe P4): Cubase / Studio Pro hide and disable tracks; FL has neither
    { "playlist.trackStates", TR_NOOP ("Playlist"), TR_NOOP ("Hide and deactivate tracks"),
      TR_NOOP ("The Playlist track menu gets Hide track, the Playlist menu Show hidden tracks and Hide unused tracks, and the Channel rack and Mixer menus Deactivate: a deactivated channel or insert unloads its plugins and is silent, its settings kept. Also always on in the Clip-launch and Simple layouts."),
      "ui-options.txt:trackStates" },
    // round 190pe (research190oe P20): Cubase's Track Versions, Pro Tools' playlists; FL has none
    { "playlist.trackVersions", TR_NOOP ("Playlist"), TR_NOOP ("Track versions in the Playlist track menu"),
      TR_NOOP ("The Playlist track menu gets Track versions: named alternate versions of a track's clips, automation lanes and own insert's effects, switched from the menu or the version tag on the header; Promote copies the time selection of another version into the one that plays. Also always on in the Clip-launch layout, and for a track that has versions."),
      "ui-options.txt:trackVersions" },
    // round 190oq (issue #249): FL's Alt+M only mutes; this makes it switch both ways
    { "editing.muteKeyToggles", TR_NOOP ("Editing"), TR_NOOP ("Alt+M toggles: pressed again, it unmutes (LYNX)"),
      TR_NOOP ("In FL Studio Alt+M only mutes the selected clips or notes and Shift+Alt+M unmutes them. On: Alt+M on clips or notes that are all muted already unmutes them, in the Playlist and the Piano roll; Shift+Alt+M still unmutes. Also in the Playlist's Edit menu."),
      "ui-options.txt:muteKeyToggles" },
    // round 190tb (capture 190tb A9x / B3x): FL's plain arrows scroll the editors; LYNX had them move the selection too
    { "editing.plainArrowsMove", TR_NOOP ("Editing"), TR_NOOP ("Arrow keys move the selection without Shift (LYNX)"),
      TR_NOOP ("In FL Studio the arrow keys alone scroll the Piano roll and the Playlist, and Shift+arrows move the selected notes or clips (Ctrl+Up / Down: an octave). On: the arrows alone move the selection too, in the Pattern layout as in the Clip-launch and Simple layouts. Its only switch is here."),
      "ui-options.txt:plainArrowsMove" },
    // round 190oq (issue #252): a start page with the recent projects and templates (Bitwig's Dashboard, Studio One's Start page)
    { "general.startPage", TR_NOOP ("Windows"), TR_NOOP ("Show the start page when LYNX starts (recent projects and templates)"),
      TR_NOOP ("At start-up a page lists the recent projects (with a search box) and the templates over the start-up project, which stays open behind it (Esc keeps it). Not on the first start, which shows the welcome card, nor when a project is opened from a file. Also in File › Start page..."),
      "ui-options.txt:startPage" },
    // round 190pa (research190oe P14): REAPER's razor edits; FL's Playlist has no range on some tracks only (round 190y0,
    // issue #426: the Razor switch, Ctrl+drag copies, the Simple layout always)
    { "playlist.rangeEdits", TR_NOOP ("Playlist"), TR_NOOP ("Range edits on chosen tracks (Ctrl+Alt+drag)"),
      TR_NOOP ("Ctrl+Alt+drag in the Playlist draws a time range over only the tracks (or the one automation lane) it crosses: Delete, Cut, Copy, Paste, Duplicate, Split and Render to audio then act on just that part, clips and automation lanes; a drag inside it moves it, Ctrl+drag copies it. The tool strip also gets the Razor switch: while it is on, any drag draws a range (REAPER's razor edits). Alt+drag of a range's edge stretches what it holds, and Shift+drag adds another range: the commands then act on every range. The other tracks stay as they are. Also always on in the Simple layout and in the Clip-launch layout's Arrangement."),
      "ui-options.txt:rangeEdits" },
    // round 190qo (issue #251): Live's Collect All and Save on every save; FL and Live save the project where it is
    { "file.alwaysCollect", TR_NOOP ("Files"), TR_NOOP ("Always collect and save"),
      TR_NOOP ("Every save first copies the files the project uses from outside its folder into its Samples/Imported folder and makes the project use the copies (File › Collect all and save), so the project's folder always opens complete, here or on another computer. It takes more disk space. Also in the File menu, under Collect all and save."),
      "ui-options.txt:alwaysCollect" },
    // round 190qo (issue #215): FL asks where to save every export
    { "export.noDialog", TR_NOOP ("Files"), TR_NOOP ("Export to the File name's folder without asking"),
      TR_NOOP ("The Export window's Export... writes straight to the name its File name field gives, wildcards and folders included, inside the folder you last exported to (or the project's folder), without the file dialog. A file that exists already is still confirmed. The line under File name shows the whole path. Also in the Export window's Wildcards menu."),
      "ui-options.txt:exportNoDialog" },
    // PR #373 (DERALKERAL, round 190ue): FL 2026 opens its Save as window only for a project never saved; off in every
    // layout (it changes what FL's Save as... and Save to new project folder... open)
    { "file.saveWindowAlways", TR_NOOP ("Files"), TR_NOOP ("Save as and Save to new project folder use the Save as window (LYNX)"),
      TR_NOOP ("File › Save as... and File › Save to new project folder... open the Save as window (name, location, a project folder, the used samples copied into it) also for a project that is saved already, instead of the file dialog. Off, as in FL Studio: that window opens only for the first save of a new project, and its Skip button gives the file dialog. Its only switch is here."),
      "ui-options.txt:saveWindowAlways" },
    // round 190qr (issue #276): REAPER's "Horizontal zoom center: edit cursor or play cursor"; FL zooms around the mouse
    { "editing.zoomAtSongPosition", TR_NOOP ("Editing"), TR_NOOP ("Zoom around the song position"),
      TR_NOOP ("The wheel and the zoom keys of the Playlist and the Piano roll keep the song position (the playhead) where it is on screen while it is in view, so an exact edit point stays under the eye. Off, as in FL Studio: the wheel zooms around the mouse pointer. Also in the Playlist ruler's right-click menu › Zoom."),
      "ui-options.txt:zoomAtSongPosition" },
    // round 190ro (EXTRAS-2.md D-2; FL 2026 checked live 11-26): round 190qe's zoom keys, which had no switch. FL zooms around
    // the pointer and a second Shift+5 changes nothing, so the LYNX behaviour is an extra, off in the Pattern layout
    { "editing.zoomKeysLynx", TR_NOOP ("Editing"), TR_NOOP ("Zoom keys: LYNX's anchor, and Shift+5 again goes back (LYNX)"),
      TR_NOOP ("PgUp and PgDn zoom the Playlist and the Piano roll around the playhead while it plays on screen, else around the selected clips or notes, else around the view's center, and the zoom-to-selection key (Shift+5) pressed again goes back to the view before. Off, as in FL Studio: the keys zoom around the mouse pointer (or keep the view's left edge when the pointer is elsewhere) and Shift+5 pressed again changes nothing. Always on in the Clip-launch and Simple layouts. Also in the Playlist ruler's right-click menu › Zoom."),
      "ui-options.txt:zoomKeysLynx" },
    // round 190qr (issue #274): FL draws the clip gain handle in the clip's middle, off screen when zoomed in on a long clip
    { "playlist.gainHandleFollowsView", TR_NOOP ("Playlist"), TR_NOOP ("The clip gain handle stays in view"),
      TR_NOOP ("An audio clip's gain handle (the half circle on its bottom edge) sits in the middle of the part of the clip that shows, so it can be reached at any zoom. Off, as in FL Studio: it stays in the clip's middle. Also in the gain handle's right-click menu."),
      "ui-options.txt:gainHandleFollowsView" },
    // round 192e (issue #274's other option): REAPER keeps an item's volume in its title bar; a press there moves the clip in FL
    { "playlist.clipGainInTitle", TR_NOOP ("Playlist"), TR_NOOP ("The clip's gain in its title bar (LYNX)"),
      TR_NOOP ("With the mouse over an audio clip, its gain shows as a number at the right end of its title bar, in view at any zoom. Drag the number up or down to change the gain; right-click it for the gain menu, as on the gain handle. Off, as in FL Studio: a drag on that part of the title bar moves the clip. Also in the gain handle's right-click menu."),
      "ui-options.txt:clipGainInTitle" },
    // round 190qr (issue #280): FL 2026 closes its render window and says nothing (the hint bar shows the result in LYNX)
    { "export.doneSound", TR_NOOP ("Export"), TR_NOOP ("Play a sound when an export finishes"),
      TR_NOOP ("A short chime plays when Export audio, stems or sections are written, so a long render can run while you do something else. FL Studio plays nothing. Also in File › Export."),
      "ui-options.txt:exportDoneSound" },
    { "export.doneWindow", TR_NOOP ("Export"), TR_NOOP ("Show a window when an export finishes"),
      TR_NOOP ("A window names the file(s) written, with the peak level, and a button that shows them in their folder. Off, as in FL Studio: the hint bar says it for a few seconds. Also in File › Export."),
      "ui-options.txt:exportDoneWindow" },
    // round 190ld (DP-58, owner decision PL2; listed in rollup 0.1.32 step 2, off: it changes FL's wheel gesture): FL's
    // Edison zooms with the wheel
    { "audioEditor.wheelScrolls", TR_NOOP ("Audio editor"), TR_NOOP ("Wheel scrolls (LYNX)"),
      TR_NOOP ("In the audio editor the mouse wheel scrolls and Ctrl+wheel zooms, as in LYNX's earlier versions. Off, as in FL Studio's Edison: the wheel zooms around the mouse and Shift+wheel scrolls. Also in the audio editor's View menu."),
      "ui-options.txt:audioEditorWheelScrolls" },
    // round 190zg (owner decision D6 of round 190zb, option a: LYNX's choices stay the default; "FL-exact" gives FL Edison's)
    { "audioEditor.alternateUndo", TR_NOOP ("Audio editor"), TR_NOOP ("Undo keys follow Alternate undo mode (LYNX)"),
      TR_NOOP ("In the audio editor, Ctrl+Z and Ctrl+Alt+Z do what Alternate undo mode gives them everywhere else in LYNX (on: Ctrl+Z steps back). Off, as in FL Studio's Edison: Ctrl+Z switches between undo and redo. Its only switch is here."),
      "ui-options.txt:audioEditorAlternateUndo" },
    { "audioEditor.largeUndo", TR_NOOP ("Audio editor"), TR_NOOP ("Undo for large samples on at start (LYNX)"),
      TR_NOOP ("The audio editor starts with Edit › Enable undo for large samples ticked (the undo history has a memory cap). Off, as in FL Studio's Edison: it starts unticked, and an edit of a sample over 16 MiB clears the history. Also in the audio editor's Edit menu, for the session."),
      "ui-options.txt:audioEditorLargeUndo" },
    // round 190qg (listed in rollup 0.1.32 step 2, off: it moves every toolbar button; round 190qk's EXTRAS.md § 5)
    { "toolbar.grouped", TR_NOOP ("Toolbar"), TR_NOOP ("Grouped look (framed panels, steady spacing)"),
      TR_NOOP ("The main toolbar draws each panel in a raised frame and keeps the panels in their places when the window is resized (the spare room goes into one gap). Off, as in FL Studio: sunk panels spread over the width. Pattern layout. Also in the toolbar's right-click menu."),
      "ui-options.txt:toolbarGrouped" },
    // round 190qw (queue item 67, Discord 11-23): 0.1.29's flatter look as a theme option; kept in the theme, not in ui-options
    { "theme.softLook", TR_NOOP ("Appearance"), TR_NOOP ("Soft look (flat, muted colors, slimmer rows)"),
      TR_NOOP ("Flat steps and buttons, muted track, pattern and channel colors, slimmer Channel rack rows and plugin header, close to how LYNX 0.1.29 looked. The FL-like look stays the default. Also in Options › Theme › Appearance."),
      "theme.lynxtheme:look" },
    // rollup 0.1.32 step 3 (the owner's step-2 decisions): issue #238's theme option (round 190qj, kept in the theme) and
    // round 190qi's picker / Browser extras (LYNX-only lists; they had no switch), at their defaults: on
    { "theme.tracksFromAccent", TR_NOOP ("Appearance"), TR_NOOP ("Tracks take a muted shade of the accent color"),
      TR_NOOP ("Tracks, mixer tracks and channels without a color of their own take a muted shade of the accent. Off, or with LYNX's own red accent: FL's gray. The Tracks dot overrides it. Also in Options › Theme."),
      "theme.lynxtheme:tracksFromAccent" },
    { "plugins.recent", TR_NOOP ("Plugins"), TR_NOOP ("Recent plugins in the plugin lists"),
      TR_NOOP ("The last 8 plugins you picked, at the top of the Quick-add palette, the Plugin picker, the empty mixer slot's menu and the Channel rack's + menu. FL Studio has no Recent list. Its only switch is here."),
      "ui-options.txt:pluginRecent" },
    { "plugins.oneRow", TR_NOOP ("Plugins"), TR_NOOP ("One row per plugin installed in several formats"),
      TR_NOOP ("A plugin installed as VST3, CLAP and VST is one row: a new pick loads VST3, else CLAP, else VST, and a right-click picks another. Off, as in FL Studio: one row per build. Projects keep the format they hold. Its only switch is here."),
      "ui-options.txt:pluginOneRow" },
    { "browser.midiPreview", TR_NOOP ("Browser"), TR_NOOP ("MIDI files play when clicked in the Browser"),
      TR_NOOP ("A .mid file clicked in the Browser (or Space / Play) plays its notes on the selected channel at the project's tempo, up to 30 s. Off, as in FL Studio: nothing plays. Its only switch is here."),
      "ui-options.txt:browserMidiPreview" },
    { "browser.tabCompletes", TR_NOOP ("Browser"), TR_NOOP ("Tab completes the Browser's search"),
      TR_NOOP ("While you type in the Browser's search, the rest of a tag (#word) or a folder name shows greyed after the text, and Tab takes it. Off: nothing is completed. Its only switch is here."),
      "ui-options.txt:browserTabCompletes" },
    // issue #323 (round 190se; FL 2026 checked live 11-27): FL's double click on a sample only previews it; LYNX's new channel
    // from it is an extra, off in the Pattern and Simple layouts, always on in Clip-launch (Live loads it into the track)
    { "browser.doubleClickAdds", TR_NOOP ("Browser"), TR_NOOP ("Double-click a sample in the Browser to add it to a new channel (LYNX)"),
      TR_NOOP ("A double click on an audio file in the Browser makes a new Sampler channel with it. Off, as in FL Studio: a double click only previews the sample, Enter loads it into the selected channel and the right-click menu's \"Open in a new channel\" adds it. Always on in the Clip-launch layout, as in Live. Its only switch is here."),
      "ui-options.txt:browserDoubleClickAdds" },
    // round 190vj (0.1.34 block C, the owner's 12-02 decision on study 190uh, option A): on by default, it only lists files
    { "browser.recentDownloads", TR_NOOP ("Browser"), TR_NOOP ("Recent downloads in the Browser (LYNX)"),
      TR_NOOP ("The Browser lists the audio files that arrive in your Downloads folder, newest first, each with an Analyze button (tempo, key, loudness, Use in project), and a notice offers to analyze a new one. LYNX watches the folder only once you open the entry, on the system's change notifications. Off: no entry and no notice. Its only switch is here."),
      "ui-options.txt:browserRecentDownloads" },
    // round 190so (0.1.33 block A3, the Playlist view group; FL 2026 checked live 11-29, NOTES.md of the round)
    // #293: REAPER's "Pin tracks to top of arrange view"; FL's track menu has no pin (on: nothing shows until a track is pinned)
    // issue #503 (round 190yr): REAPER's "Visual spacer"; FL's track menu has none (on: nothing shows until a spacer is
    // inserted)
    { "playlist.trackSpacers", TR_NOOP ("Playlist"), TR_NOOP ("Visual spacers between Playlist tracks (LYNX)"),
      TR_NOOP ("The Playlist track menu gets Visual spacer: Insert spacer above or below the selected tracks leaves an empty band there, to set groups of tracks apart (the drums from the vocals, a reference track at the top), as in REAPER. Remove spacers takes them away. The spacers are saved with the project; nothing that plays changes. Off: the menu goes and the tracks sit together, as in FL Studio; the spacers stay in the project. Its only switch is here."),
      "ui-options.txt:trackSpacers" },
    // issue #503 for the Mixer (round 190yv): the same band between Mixer strips; FL's Mixer has its own Separator (a line
    // that also sets groups apart), this one is a view only (on: nothing shows until a spacer is inserted)
    { "mixer.trackSpacers", TR_NOOP ("Mixer"), TR_NOOP ("Visual spacers between Mixer strips (LYNX)"),
      TR_NOOP ("The Mixer track menu gets Visual spacer: Insert spacer left or right of the selected strips leaves an empty band there, to set groups of strips apart, as in REAPER. Unlike FL Studio's Separator it does not make a group. Remove spacers takes them away. The spacers are saved with the project; nothing that plays changes. Off: the menu goes and the strips sit together, as in FL Studio; the spacers stay in the project. Its only switch is here."),
      "ui-options.txt:mixerSpacers" },
    { "playlist.pinnedTracks", TR_NOOP ("Playlist"), TR_NOOP ("Pin tracks to the top of the Playlist (LYNX)"),
      TR_NOOP ("The Playlist track menu gets Pin to top: a pinned track stays in a band under the ruler while the other tracks scroll under it, as in REAPER (a pinned group header takes its group along). The pins are saved with the project. Off: the menu item goes and every track scrolls, as in FL Studio; the pins stay in the project. Its only switch is here."),
      "ui-options.txt:pinnedTracks" },
    // #294 (yannikthegenius) and kainproctor (Discord 11-25): Live's and Bitwig's return / effect tracks and Master at the
    // bottom of the arrangement; FL's Playlist shows clip tracks only (off: it takes room from the clip tracks)
    { "playlist.mixerRows", TR_NOOP ("Playlist"), TR_NOOP ("Master and return rows at the bottom of the Playlist (LYNX)"),
      TR_NOOP ("A section under the Playlist's tracks shows the return inserts (the ones other inserts send to) and the Master, as Live and Bitwig keep them at the bottom of the arrangement: a level meter with the dB scale and the peak, mute, solo and the volume of each, without opening the Mixer. Its right-click menu picks the rows. Also in the Playlist menu › View."),
      "ui-options.txt:playlistMixerRows" },
    // #292 (yannikthegenius, round 190sw): REAPER's "Graphical Sends" script draws the routing as cables beside the tracks;
    // FL draws routing cables only in its Mixer (off: the gutter takes 40 px of the Playlist's width)
    { "playlist.routingCables", TR_NOOP ("Playlist"), TR_NOOP ("Routing cables beside the Playlist tracks (LYNX)"),
      TR_NOOP ("A narrow column left of the Playlist's track headers draws the selected track's routing as cables: its route to the Master, its sends and sidechains to other inserts (red), and what comes into it (blue). Each cable ends at the row that shows that insert (a linked track, a Master or return row) or at a numbered tag. Point at a cable to read it, double-click it to open the Mixer there. FL Studio shows routing cables only in the Mixer. Also in the Playlist menu › View."),
      "ui-options.txt:routingCables" },
    // issue #409 (round 190vm, yannikthegenius): FL's plain press on the ruler sets the song position, even inside a time
    // selection (REA_rodada168t); FL moves a selection with Shift+drag and its nearer edge with a right-drag
    { "playlist.timeSelectionDrag", TR_NOOP ("Playlist"), TR_NOOP ("Drag a time selection on the ruler: move it, or resize it at its edges (LYNX)"),
      TR_NOOP ("On the Playlist's ruler a plain drag inside the time selection moves it, and its left and right edges are handles that make it longer or shorter. Off, as in FL Studio: a plain press on the ruler sets the song position; Shift+drag moves the selection and a right-drag moves its nearer edge. Always on in the Clip-launch and Simple layouts. Its only switch is here."),
      "ui-options.txt:timeSelectionDrag" },
    // #295: REAPER's track meter with the dB marks and the peak; FL's header level is a 9 px stereo bar (round 190w)
    { "playlist.wideMeters", TR_NOOP ("Playlist"), TR_NOOP ("Wide track meters with the dB scale (LYNX)"),
      TR_NOOP ("The level meters at the right of the Playlist's track headers get wider, with the dB scale on tall rows and the highest peak since a reset above the bars (a click on it resets it, Alt+click every one). The header column gets a little wider, so the track names keep their room. Off, as in FL Studio: a thin stereo bar. Also in the Playlist menu › View › Track headers."),
      "ui-options.txt:playlistWideMeters" },
    // #294's second part: FL 2026 shows the toolbar meter's level only in the hint bar, under the mouse
    { "toolbar.meterValues", TR_NOOP ("Toolbar"), TR_NOOP ("Peak values on the output meter (LYNX)"),
      TR_NOOP ("The toolbar's output meter shows the highest peak of each side since a reset as a number in dBFS beside its bars, red from 0 dB; a click on the numbers resets them. FL Studio shows the level only in the hint bar while the mouse is over the meter. Also in the output meter's right-click menu."),
      "ui-options.txt:toolbarMeterValues" },
    // #343: REAPER's "Secondary time unit", Logic's two-line display; FL shows one unit at a time
    { "toolbar.secondaryTime", TR_NOOP ("Toolbar"), TR_NOOP ("A second time readout beside the song position (LYNX)"),
      TR_NOOP ("Beside the toolbar's time display a smaller readout shows the song position in another unit at the same time (bars when the main one shows time, time when it shows bars, or SMPTE), as REAPER's secondary time unit and Logic's display do. The main display stays as it is; when the toolbar has no room for it, it is in the » menu at the toolbar's right end. Also in the time display's right-click menu › Secondary time unit (LYNX)."),
      "ui-options.txt:secondaryTime" },
    // #312: REAPER's number keys; FL 2026 uses them in its Playlist (1-5 zoom, 7-9 pitch / reverse clips, notes with the typing keyboard)
    { "playlist.markerNumberKeys", TR_NOOP ("Playlist"), TR_NOOP ("Number keys 1-9 jump to time markers (REAPER)"),
      TR_NOOP ("With the Playlist focused and the typing keyboard off, 1 to 9 move the song position to the first to ninth time marker, as in REAPER. Off, as in FL Studio, where those keys zoom (1-5) and pitch or reverse the selected clips (7-9). \"Jump to time marker 1...9\" can also get keys of their own in Manage shortcuts. Its only switch is here."),
      "ui-options.txt:markerNumberKeys" },
    // Discussion #486 (round 193d): the Tracker is LYNX's own window; someone who doesn't use it can have it out of the way
    { "general.tracker", TR_NOOP ("Windows"), TR_NOOP ("Show the Tracker (LYNX)"),
      TR_NOOP ("The Tracker shows a pattern's notes as rows and channels. Off, the menus, the command palette, the guides and the Simple layout's dock don't offer it, its window closes, and Shift+F7 is free for a shortcut of your own. Your notes and projects stay as they are, and .mod, .xm, .s3m and .it files still open. Its only switch is here."),
      "ui-options.txt:trackerShown" },
    // #305: FL 2026 does nothing on a double-click on its empty workspace (live check 190so, w2-w4)
    { "general.emptyDoubleClick", TR_NOOP ("Windows"), TR_NOOP ("Double-click the empty workspace to show the Playlist (LYNX)"),
      TR_NOOP ("A double click on the empty space behind the windows brings the Playlist back, and the card there says so. FL Studio does nothing there. Its only switch is here."),
      "ui-options.txt:emptyDoubleClick" },
    // issue #304 (round 190sv; REAPER's action markers and =START / =END; FL 2026's marker actions are unchanged): on by
    // default, only markers named so do anything
    { "markers.commands", TR_NOOP ("Playlist"), TR_NOOP ("Command markers: a marker named !stop, !pause, !goto 9 or !metronome runs it (LYNX)"),
      TR_NOOP ("When Song playback reaches a marker whose name starts with \"!\", it runs that command: !stop stops (and goes back as Stop does), !pause pauses there, !goto 9 jumps to bar 9 (or !goto Chorus to the marker named Chorus), !metronome on / off / alone switches the click. REAPER's numbers !1016, !1008 and !40364 work too. The export plays straight through, as with FL's marker actions. Its only switch is here."),
      "ui-options.txt:commandMarkers" },
    { "markers.range", TR_NOOP ("Playlist"), TR_NOOP ("Markers named =START and =END set the song's export range (LYNX)"),
      TR_NOOP ("An export of the whole song starts at a marker named =START and ends at one named =END (either alone works), as in REAPER, so the range needs no selection and does not follow the song's length. Its only switch is here."),
      "ui-options.txt:rangeMarkers" },
    // issue #273 (round 190sr; FL 2026 checked live: its Select tool only selects, in the Playlist and the Piano roll)
    { "editing.selectToolResizes", TR_NOOP ("Editing"), TR_NOOP ("The Select tool resizes clips and notes from their edges (LYNX)"),
      TR_NOOP ("With the Select tool, dragging the edge of a clip in the Playlist or of a note in the Piano roll resizes it, as the Pencil does; a press anywhere else still selects. Off, as in FL Studio: the Select tool only selects. Its only switch is here."),
      "ui-options.txt:selectToolResizes" },
    // issue #591 (round 193c, core/GridFollowsSnap.h; FL's Playlist draws its grid by zoom): off by default
    { "playlist.gridFollowsSnap", TR_NOOP ("Playlist"), TR_NOOP ("Grid lines follow the snap value (LYNX)"),
      TR_NOOP ("With a fixed snap value (steps, beats, a bar), the Playlist draws its grid lines at that value instead of by zoom, as long as they are at least 6 px apart; closer, it draws the zoom's grid. The Piano roll already draws its finest lines at the snap value. Off, as in FL Studio: the grid follows the zoom. Also at the end of the Playlist snap box's list."),
      "ui-options.txt:gridFollowsSnap" },
    // issue #592 (round 193c; FL's Select tool only selects): off by default
    { "pianoRoll.selectToolMoves", TR_NOOP ("Piano Roll"), TR_NOOP ("Move notes with the Select tool (LYNX)"),
      TR_NOOP ("With the Select tool, dragging a note in the Piano roll moves it and the other selected notes, as the Draw tool does; a press on empty space still draws a selection box, and a click selects the note. Off, as in FL Studio: the Select tool only selects. Also in the Piano roll's View menu."),
      "ui-options.txt:selectToolMoves" },
    // issue #320 (round 190sr; FL 2026 checked live: an Alt+click on a slot opens the plugin, as a click): off by default
    { "mixer.altClickDeletes", TR_NOOP ("Mixer"), TR_NOOP ("Alt+click on an effect slot deletes it (LYNX)"),
      TR_NOOP ("Alt+click on a filled insert slot, in the Mixer or in a linked Playlist track's effects list, deletes its effect after FL's confirmation (unless you ticked \"Remember my choice\"). Off, as in FL Studio: Alt+click opens the effect like a click. Its only switch is here."),
      "ui-options.txt:slotAltClickDeletes" },
    // issue #370 (round 190ua; FL 2026 checked live: FL copies an effect by dragging its slot menu's "Save preset as...",
    // which LYNX has too; a slot's name dragged out of the Effects panel does nothing in FL)
    { "mixer.slotDragCopy", TR_NOOP ("Mixer"), TR_NOOP ("Drag an effect slot onto another insert to copy it (LYNX)"),
      TR_NOOP ("Drag a slot's name from the Mixer's effect slots onto another mixer track: a copy of the effect with its exact settings (its mix and on / off too) goes into that track's first free slot, or into the slot you drop it on. FL Studio copies an effect by dragging \"Save preset as...\" from the slot's menu, which works here as well. Its only switch is here."),
      "ui-options.txt:slotDragCopy" },
    // round 190ss (0.1.33 block C, the customisation group)
    { "toolbar.pinnedActions", TR_NOOP ("Toolbar"), TR_NOOP ("Pinned actions from the command palette (LYNX)"),
      TR_NOOP ("Right-click a row of the command palette › Pin to toolbar: the action gets a button in a row under the toolbar (shown only once something is pinned), or in the Pinned actions panel when you show that panel. Toolbar presets keep them. FL Studio has no command palette. Also in Customize › Pinned actions."),
      "ui-options.txt:pinnedActions" },
    { "toolbar.workTime", TR_NOOP ("Toolbar"), TR_NOOP ("Working time panel (LYNX)"),
      TR_NOOP ("A toolbar panel shows how long the project has been open, summed over its saves (the working time of Project info), and the time since the last save. FL Studio shows it only in Project info. Also in the toolbar's right-click menu › Panels."),
      "ui-options.txt:toolbarGroups" },
    { "toolbar.keyboardMiddleClick", TR_NOOP ("Toolbar"), TR_NOOP ("Middle-click the typing keyboard button to open the instrument it plays (LYNX)"),
      TR_NOOP ("A middle click on the toolbar's typing keyboard button opens the window of the instrument the typing keyboard plays (the selected channel), or the Channel rack when there is none. FL Studio does nothing on that click. Its only switch is here."),
      "ui-options.txt:keyboardMiddleClick" },
    { "playlist.headerRoom", TR_NOOP ("Playlist"), TR_NOOP ("Wide linked track headers show an I/O column (LYNX)"),
      TR_NOOP ("When the track header column is made wider, a linked track's volume fader stops at 150 px and the room shows the track's input, output and sends instead, as REAPER's track panel does. Off: the fader gets as long as the header. Also in Customize › Track header, with the choice of what the linked headers show."),
      "ui-options.txt:headerRoom" },
    // #349 (round 190tr): REAPER's "Defaults for media item fades/crossfades"; FL has per-clip fades only and a fresh cut is
    // seamless there, so all three are off (FL-exact). Length and shape: Settings › Project › Clip fades and crossfades.
    { "clipFades.imported", TR_NOOP ("Playlist"), TR_NOOP ("Imported and dropped audio clips get a fade in and out (LYNX)"),
      TR_NOOP ("A new audio clip made from a file (dropped on the Playlist or a track header, or added from the Browser) starts with the default fade at both ends. FL Studio's new clips have no fade. Also in Settings › Project › Clip fades and crossfades, with the length and shape."),
      "ui-options.txt:clipFades (imported)" },
    { "clipFades.recorded", TR_NOOP ("Playlist"), TR_NOOP ("Recorded audio clips get a fade in and out (LYNX)"),
      TR_NOOP ("Every take placed in the Playlist after a recording starts with the default fade at both ends, as REAPER's recorded items do. FL Studio's takes have no fade. Also in Settings › Project › Clip fades and crossfades, with the length and shape."),
      "ui-options.txt:clipFades (recorded)" },
    { "clipFades.split", TR_NOOP ("Playlist"), TR_NOOP ("A cut gives both pieces a fade at the cut (LYNX)"),
      TR_NOOP ("The Knife, Split here, Ctrl+E, a split at the song position, Chop and a time selection's Split give each piece the default fade where it was cut, so the pieces stay click-free after you move them apart. Off: the pieces join seamlessly, as in FL Studio. Also in Settings › Project › Clip fades and crossfades, with a crossfade at the cut."),
      "ui-options.txt:clipFades (split)" },
    // #339 / #340 (round 190st): FL 2026 cuts on release whatever Escape does, and draws its blue line only while the
    // Slice tool is held (live check 190sk)
    { "playlist.sliceEscape", TR_NOOP ("Playlist"), TR_NOOP ("Escape cancels a slice in progress (LYNX)"),
      TR_NOOP ("While the Slice tool is held down in the Playlist, Escape drops the cut and nothing changes. FL Studio cuts when you let go, whatever you press. Its only switch is here."),
      "ui-options.txt:sliceEscape" },
    { "playlist.sliceHoverLine", TR_NOOP ("Playlist"), TR_NOOP ("The Slice tool shows its line before you click (LYNX)"),
      TR_NOOP ("With the Slice tool, a faint line follows the mouse over the clips and shows where a click would cut, snapped to the grid as the cut will be. FL Studio shows its line only while the button is held. Its only switch is here."),
      "ui-options.txt:sliceHoverLine" },
    // issue #490 (round 190xm): FL 2026's Alt+wheel zooms the track heights around the mouse; off by default
    { "playlist.zoomKeepsTrackTop", TR_NOOP ("Playlist"), TR_NOOP ("Vertical zoom keeps the hovered track's top in place (LYNX)"),
      TR_NOOP ("Alt+wheel over the Playlist changes the track heights while the top of the track under the mouse stays where it is, so that track grows downwards. Off, as in FL Studio: the zoom centers on the mouse. Its only switch is here."),
      "ui-options.txt:zoomKeepsTrackTop" },
    // issue #477 (round 190xm): FL's right click deletes in the Pattern layout; Live's and BandLab's opens the clip menu
    { "playlist.rightClickDeletes", TR_NOOP ("Playlist"), TR_NOOP ("Right-click deletes Playlist clips in every layout (FL)"),
      TR_NOOP ("In the Clip-launch and Simple layouts a right click on a Playlist clip deletes it, and a right drag deletes every clip it crosses, as in FL Studio and the Pattern layout. The clip menu stays on the small menu icon at the clip's top left. The clip grid keeps its own menu. Off: a right click on a clip opens its menu there. Its only switch is here."),
      "ui-options.txt:rightClickDeletesClips" },
    // round 190xw (B8): the Simple / Clip-launch Playlist's short tool set (core/LayoutStyle.h); on by default, FL's
    // Pattern layout keeps its whole strip
    { "playlist.shortToolSets", TR_NOOP ("Playlist"), TR_NOOP ("Short tool sets in the Simple and Clip-launch layouts"),
      TR_NOOP ("The Simple layout's Playlist toolbar shows Draw, Slice, Delete and Select, the Clip-launch layout's Draw and Select, and a More tools button lists every tool. Every tool key works as before. Off: FL Studio's whole tool strip in every layout. Also in the More tools menu."),
      "ui-options.txt:shortToolSets" },
    // #316 (round 190st): FL 2026 draws a WAV's cue points on the clip without names (live check 190st fl-04)
    { "playlist.fileMarkerHints", TR_NOOP ("Playlist"), TR_NOOP ("Name a file's markers in the hint bar (LYNX)"),
      TR_NOOP ("Pointing at a marker or region flag of a WAV on an audio clip shows its name and time in the hint bar. FL Studio draws the flags without names. Its only switch is here."),
      "ui-options.txt:fileMarkerHints" },
    // round 190zk-C (ledger D-tempoDetect:4.0:ca8e89): FL's Tempo detection dialog has no picture of the beats
    { "playlist.tempoBeatPreview", TR_NOOP ("Playlist"), TR_NOOP ("Beat preview in Tempo detection (LYNX)"),
      TR_NOOP ("The Tempo detection dialog (an audio clip's Detect tempo) shows the sample's waveform with the beats the estimated tempo gives, bars brighter; pointing at a button shows that tempo's beats. FL Studio's dialog has text only. Its only switch is here."),
      "ui-options.txt:tempoBeatPreview" },
    // #314 (round 190st): REAPER's stretch marker rate; FL has no stretch markers in its Playlist
    { "playlist.stretchSpeeds", TR_NOOP ("Playlist"), TR_NOOP ("Show stretch speeds on clips (LYNX)"),
      TR_NOOP ("While a stretch marker is pointed at or dragged, each part of the clip between two markers shows its playback speed (x1.25 faster, x0.80 slower) and a light tint. Its only switch is here."),
      "ui-options.txt:stretchSpeeds" },
    // #291 (round 190st): with STRETCH on, FL moves the clip from that band and scrolls with the wheel (live check 190st)
    { "playlist.stretchGrip", TR_NOOP ("Playlist"), TR_NOOP ("Stretch grip under audio clip titles (Pattern layout, LYNX)"),
      TR_NOOP ("With the Playlist's STRETCH switch on, the band under an audio clip's title stretches the clip from its start: drag a beat of it onto the grid line you want (Alt: no snap, Shift: fine), or turn the wheel over it (one grid step, Alt: a tenth). In FL Studio that band moves the clip, so this is off in the Pattern layout. Its only switch is here."),
      "ui-options.txt:stretchGrip" },
    { "playlist.stretchGripOther", TR_NOOP ("Playlist"), TR_NOOP ("Stretch grip under audio clip titles (Clip-launch and Simple layouts, LYNX)"),
      TR_NOOP ("The same stretch grip in the Clip-launch and Simple layouts, where no FL gesture uses that band. Its only switch is here."),
      "ui-options.txt:stretchGripOther" },
    // #291 (round 192e): around the song position instead of from the clip's start
    { "playlist.stretchFromPosition", TR_NOOP ("Playlist"), TR_NOOP ("Stretch from the song position (LYNX)"),
      TR_NOOP ("With the song position inside an audio clip, the stretch grip, its wheel and the stretch shortcuts keep the audio at the song position where it is, and the clip stretches on both sides of it. A pin on the grip shows the place. Off: the clip stretches from its start. Also in the right-click menu of the Playlist's STRETCH button."),
      "ui-options.txt:stretchFromPosition" },
    // #277 (round 192e): FL draws the line at every zoom in the waveform's own color
    { "playlist.softMiddleLine", TR_NOOP ("Playlist"), TR_NOOP ("Softer middle line over audio clips zoomed in to the samples (LYNX)"),
      TR_NOOP ("Zoomed in until an audio clip shows its samples, the line through the clip's middle steps back and the samples' own line is a little thicker, so the two read apart. Zoomed out the clips look as in FL Studio. Off, as in FL Studio: the line is as strong as the waveform at every zoom. Also in Playlist › View › Middle line over audio clips."),
      "ui-options.txt:softMiddleLine" },
    // issue #356 (round 190te, core/LatencyTransport.h): FL tells every slot the mixer's position; REAPER and Bitwig the
    // position of the slot's own audio. An FL project can sound different with it on: off in the Pattern layout
    // round 190ug (owner decision; Live's "Auto-Warp Long Samples"): core/ClipWarp.h dropAutoWarps
    { "audio.autoWarpDrop", TR_NOOP ("Playlist"), TR_NOOP ("Audio dropped on the Playlist follows the tempo (Pattern layout, LYNX)"),
      TR_NOOP ("A loop or a long recording dropped on the Playlist gets warp markers at once (its tempo from its name, else from its audio), so it plays in time and follows the project's tempo, as in Ableton Live. Short one-shots keep their own speed. FL Studio places audio at its own speed, so this is off in the Pattern layout. Its only switch is here."),
      "ui-options.txt:autoWarpDrop" },
    { "audio.autoWarpDropClipLaunch", TR_NOOP ("Playlist"), TR_NOOP ("Audio dropped in the Clip-launch layout follows the tempo"),
      TR_NOOP ("The same in the Clip-launch layout, on the clip grid and on the Playlist: a dropped loop or long recording is warped to the project's tempo at once, as Live does by default. Short one-shots keep their own speed. Its only switch is here."),
      "ui-options.txt:autoWarpDropClipLaunch" },
    { "plugins.latencyTransport", TR_NOOP ("Plugins"), TR_NOOP ("Tempo-synced effects follow the latency before them (Pattern layout, LYNX)"),
      TR_NOOP ("An effect placed after effects that add latency (a linear-phase EQ, a look-ahead limiter) gets its audio that much later, but FL Studio tells it the song position of the insert's input, so an LFO or volume shaper (ShaperBox, LFOTool, Gross Beat) runs early. With this on, each effect is told the position of the audio it gets, as in REAPER and Bitwig. An FL project with such a chain then sounds different from FL Studio, so this is off in the Pattern layout. Its only switch is here."),
      "ui-options.txt:latencyTransport" },
    { "plugins.latencyTransportOther", TR_NOOP ("Plugins"), TR_NOOP ("Tempo-synced effects follow the latency before them (Clip-launch and Simple layouts, LYNX)"),
      TR_NOOP ("The same in the Clip-launch and Simple layouts: each effect is told the song position of the audio it gets, so tempo-synced effects stay on the beat wherever they sit in a chain. Its only switch is here."),
      "ui-options.txt:latencyTransportOther" },
    // issue #365 (round 190tp): FL 2026 does nothing when a track header is dragged without a modifier (live check)
    { "playlist.dragMovesTracks", TR_NOOP ("Playlist"), TR_NOOP ("Drag a track header to move the track (LYNX)"),
      TR_NOOP ("Dragging a Playlist track header up or down moves the track there (with its group; right / left puts it into or out of a group), as in most other DAWs. Off: only Alt+drag moves, and FL Studio's Shift+wheel and the track menu's Move up / down stay as they are. FL Studio does nothing on that drag. Its only switch is here."),
      "ui-options.txt:trackDragMoves" },
    // issue #366 (round 190tp): FL 2026 pastes nothing copied in a file manager (live check)
    { "editing.pasteOsFiles", TR_NOOP ("Editing"), TR_NOOP ("Ctrl+V pastes files copied in the file manager (LYNX)"),
      TR_NOOP ("Audio or MIDI files copied in Explorer, Finder or another file manager are pasted with Ctrl+V as if they were dropped there: in the Playlist at the playhead on the selected track, in the Channel rack as new channels, in the Browser into the selected folder. Only when they were copied after LYNX's own last copy (or LYNX's clipboard is empty): otherwise Ctrl+V pastes LYNX's clips, steps or notes as before. FL Studio ignores such files. Its only switch is here."),
      "ui-options.txt:pasteOsFiles" },
    // issue #390 (round 190ut, core/RackGroup.h): FL 2026 turns only the dragged channel's knob and mutes only the clicked
    // channel of a multi-selection, with any modifier (live check); its Shift does nothing on these knobs
    { "rack.shiftDragSelection", TR_NOOP ("Channel Rack"), TR_NOOP ("Shift+drag a selected channel's volume or pan knob: every selected channel follows (LYNX)"),
      TR_NOOP ("With several channels selected in the Channel rack, Shift+drag on the volume or pan knob of one of them moves that knob on every selected channel, each by the same amount. FL Studio's Shift does nothing on these knobs. Its only switch is here."),
      "ui-options.txt:rackShiftDragSelection" },
    // issue #451 (round 190y6, core/RowGrid.h): FL 2026 has no step length per channel (REA: its rack and channel forms);
    // on by default: a column and a menu, FL's 1/16 rows, gestures and files unchanged until a row gets a length
    { "rack.stepLengths", TR_NOOP ("Channel Rack"), TR_NOOP ("Step length per row: polyrhythms in the step sequencer (LYNX)"),
      TR_NOOP ("Each Channel rack row can have its own step length (1/8, 1/8T, 1/16 5:4...): its steps are drawn at their real duration and its loop point counts them, so rows of different lengths and rates play against each other. Set it in the step-length column (shown with Advanced looping or once a row has a length) or the channel menu's Step length. FL Studio's rows all use 1/16; exports write the notes where they play. Its only switch is here."),
      "ui-options.txt:rackStepLengths" },
    { "rack.selectionControls", TR_NOOP ("Channel Rack"), TR_NOOP ("Knobs and mute switches of a selected channel change every selected channel (LYNX)"),
      TR_NOOP ("With several channels selected in the Channel rack, a plain drag or reset of one of their volume or pan knobs, and a click on one of their mute switches, act on every selected channel, as Ableton Live's mixer does. Off, as in FL Studio: only that channel changes (the channel menu's Mute selected stays). Its only switch is here."),
      "ui-options.txt:rackSelectionControls" },
    // issue #536 (round 191k-B, core/StepPreview.h): FL 2026's step clicks are silent (REA_rodada165a / 165z-b); on by default
    // (a sound on a click FL leaves silent, no file or key change): "FL-exact" turns it off
    { "rack.stepPreview", TR_NOOP ("Channel Rack"), TR_NOOP ("Play a step's sound when it is turned on (LYNX)"),
      TR_NOOP ("Clicking a step on in the Channel rack's step sequencer plays its channel once, through the channel's mixer track, while the song is stopped. A step turned off stays silent, and nothing is added to the undo history. FL Studio's step clicks are silent. Its only switch is here."),
      "ui-options.txt:rackStepPreview" },
    // round 190vq (issue #407): FL renumbers the default-named patterns after a clone (live check, round 190ri); on by default
    // at the owner's brief, a name only, no gesture, key, file field or sound changes
    { "patterns.cloneKeepsNames", TR_NOOP ("Playlist"), TR_NOOP ("Keep existing pattern names when cloning"),
      TR_NOOP ("On by default: Clone (Patterns menu, the Picker's pattern menu, Ctrl+Shift+C) names the copy after its source (\"Pattern 3 #2\") and leaves every other pattern's name as it is. Off, as in FL Studio: a copy of a pattern with a default name takes the next number and the default-named patterns after it move down one (Pattern 4 becomes Pattern 5). Its only switch is here."),
      "ui-options.txt:cloneKeepsNames" },
    // round 190wm (issue #456, yannikthegenius): off = FL's rule (a pattern plays the channels; their knobs are the channel's)
    { "patterns.uniqueClonesChannels", TR_NOOP ("Playlist"), TR_NOOP ("Make unique also clones the pattern's channels"),
      TR_NOOP ("Make unique (the clip menu, Edit, Shift+V while dragging a copy) also clones every channel the pattern plays and moves the copy's notes to the clones, so the copy has its own volume, pan and settings. Off, as in FL Studio: the copy gets its own notes but plays the same channels. Its only switch is here."),
      "ui-options.txt:uniqueClonesChannels" },
    // round 190wm (issue #476, yannikthegenius): off since 0.1.35, a plain click selects the track (the column is a LYNX extra, #300)
    { "playlist.ioOneClick", TR_NOOP ("Playlist"), TR_NOOP ("A click on the I/O column opens the Mixer routing (LYNX)"),
      TR_NOOP ("On a linked track header's I/O column a plain click shows the track's routing in the Mixer, as before 0.1.35. Off: a plain click selects the track like the rest of the header, and Ctrl+click shows the routing. Also in Customize › Track header."),
      "ui-options.txt:ioOneClick" },
    // round 190wm (issue #468, audio2000): on by default (the owner's decision); no sound changes while the signal is sane
    { "audio.outputGuard", TR_NOOP ("Mixer"), TR_NOOP ("Output guard"),
      TR_NOOP ("On by default: when the sound turns invalid or runs away (far over 0 dBFS for a moment, as a filter or a feedback loop that blows up), the output is muted at once, every effect and plugin is reset (Stop sound), a notice says so, and the sound comes back once it is clean. A normal mix, however loud, is never touched. Off: the output is only clamped to full scale. Its only switch is here."),
      "ui-options.txt:outputGuard" },
    // round 191m (issue #468, audio2000's armed-track loop): on by default; no sound changes unless the output comes back
    // on a monitored input
    { "audio.loopGuard", TR_NOOP ("Mixer"), TR_NOOP ("Input loop guard"),
      TR_NOOP ("On by default: when what LYNX plays comes back on an input an armed track is listening to (the input is a monitor of the output, a loopback, or a microphone at the speakers), the input is no longer heard, so the sound can't go round and grow; a notice says so and has a button to hear the input again. Recording goes on. Off: the input is always heard as the track's monitoring says. Its only switch is here."),
      "ui-options.txt:loopGuard" },
    // round 190zk (round 190zh's owner decision 1, core/Pdc.h automatedSlotFade): on by default, LYNX's crossfade as before;
    // off (and "FL-exact"): FL's step
    { "mixer.automatedSlotFade", TR_NOOP ("Mixer"), TR_NOOP ("Effect slots switched by automation fade (LYNX)"),
      TR_NOOP ("On by default: when an automation clip switches a mixer effect slot on or off, the slot crossfades in about 3 ms, as the slot's own switch does, so the switch never clicks. Off, as in FL Studio: the slot steps on or off at once. Its only switch is here."),
      "ui-options.txt:automatedSlotFade" },
    // round 190zk (audit E-smartDisable a24bfd, core/MixerOps.h showSleepingSlots): visual only, on by default
    { "mixer.sleepingSlots", TR_NOOP ("Mixer"), TR_NOOP ("Sleeping effect slots show a dim LED (LYNX)"),
      TR_NOOP ("On by default: in the Mixer's effect slots, the LED of an effect that Smart disable has left out while its input is silent turns dim, and its hint says so; it lights up again as soon as sound comes back. FL Studio shows nothing. Its only switch is here."),
      "ui-options.txt:sleepingSlots" },
    // round 190wx (0.1.35 robustness, C11): on by default; hosting only, no gesture, file or sound change
    { "plugins.crashProneSeparate", TR_NOOP ("Plugins"), TR_NOOP ("Crash-prone plugins run in a separate process (LYNX)"),
      TR_NOOP ("Plugins that crashed on this computer before, and the few that crash most often in LYNX's crash reports, run in a process of their own, so a crash closes that plugin and not your project. Off, as in FL Studio: every plugin runs inside LYNX unless you make it bridged. Its only switch is here."),
      "ui-options.txt:crashProneSeparate" },
    // issue #522 (round 190zs, core/PluginTitle.h): visual only, on by default; FL's plugin windows show no format
    { "plugins.formatInTitle", TR_NOOP ("Plugins"), TR_NOOP ("Plugin format in plugin window titles (LYNX)"),
      TR_NOOP ("A third-party plugin's window title says its format after its name, as \"Compressor [VST3]\" (VST2, VST3, CLAP, LV2 or AU; \"32-bit\" for a plugin in the 32-bit bridge). FL Studio shows no format: switch this off for FL's titles. Its only switch is here."),
      "ui-options.txt:pluginFormatInTitle" },
    // round 191u (item d2, core/Discover.h): visual only, on by default; FL's docked plugin windows have no such button
    { "plugins.popOutButton", TR_NOOP ("Plugins"), TR_NOOP ("Pop-out button on docked plugin windows (LYNX)"),
      TR_NOOP ("A docked plugin window's title strip has a button that pops it out into a window of its own, which you can move anywhere, even outside LYNX; a popped-out window's header has one to dock it back. FL Studio has only its menu's Detached item, which stays. Its only switch is here."),
      "ui-options.txt:pluginPopOutButton" },
    // round 191u (items c1, c2, e1; owner decision O6, core/Discover.h): off by default, on in FL-exact
    { "menus.flExact", TR_NOOP ("Windows"), TR_NOOP ("FL-exact menus"),
      TR_NOOP ("Puts the menu bar back as it was before LYNX's own sections: Layout style in the middle of View, Welcome... in Help without Work like or What LYNX can do, and no LYNX SHARE groups in Add, Options, Tools and File › Export. The FL-exact button turns it on. Its only switch is here."),
      "ui-options.txt:menusFlExact" },
    // round 191u (round 2, item a1; owner decision O2): visual, on by default, off in FL-exact
    { "toolbar.searchField", TR_NOOP ("Toolbar"), TR_NOOP ("Search field for the command palette (LYNX)"),
      TR_NOOP ("The command palette's magnifier becomes a field reading \"Search ( ? )\" where the toolbar has room, so it is easy to find; a click or ? opens the palette. Off: the magnifier alone. Its only switch is here."),
      "ui-options.txt:toolbarSearchField" },
    // round 191u (round 2, item b1): visual, on by default; FL-exact and FL-exact menus leave it out
    { "menus.lynxCategory", TR_NOOP ("Plugins"), TR_NOOP ("LYNX SHARE group in the Add and slot menus (LYNX)"),
      TR_NOOP ("The Add menu, the Channel rack's + and the mixer slot menus start with a LYNX SHARE group of LYNX's own instruments and effects, which also stay in their usual folders; the Plugin picker lists the instruments under LYNX SHARE. Its only switch is here."),
      "ui-options.txt:menusLynxCategory" },
    // round 191u (round 2, item b1): visual, on by default, off in FL-exact
    { "startPage.suggestions", TR_NOOP ("Windows"), TR_NOOP ("\"Did you know\" cards on the start page (LYNX)"),
      TR_NOOP ("The start page shows three of LYNX's own features under the recent projects, each with Try it and a close button, three others at the next start, and offers \"Choose a layout\" among the ways to start. Also the tick \"Show suggestions on the start page\" hides the cards."),
      "ui-options.txt:startPageSuggestions" },
    // round 191u (round 3, item c3; owner decision O1): visual, on by default in every layout, off in FL-exact
    { "toolbar.layoutSwitch", TR_NOOP ("Toolbar"), TR_NOOP ("Layout switch beside the menus (LYNX)"),
      TR_NOOP ("A small button right of the menus names the layout in use (Pattern, Clip-launch or Simple); a click offers the three layouts and Work like. It hides when the window is too narrow for it. Also in View, the first row."),
      "ui-options.txt:toolbarLayoutSwitch" },
    // issue #588 (round 193c, core/Discover.h): visual only, on by default, off in FL-exact
    { "toolbar.litPinCue", TR_NOOP ("Toolbar"), TR_NOOP ("A pin that is on shows a bar and bold text (LYNX)"),
      TR_NOOP ("A pinned action that is on gets a short accent bar at its left edge and its name in bold, so it stands out from pins with a colour of their own. So that a pin turning on never moves the others, every pin takes the width of its name in bold, and a few fewer fit before the overflow button. Off: only the accent colour shows that it is on. Its only switch is here."),
      "ui-options.txt:toolbarLitPinCue" },
    // issue #566 (round 193b, core/WindowTitle.h): off by default
    { "general.titleVersion", TR_NOOP ("Windows"), TR_NOOP ("The version in the window's title (LYNX)"),
      TR_NOOP ("The main window's title shows the version after the name, before the project: LYNX SHARE 0.1.36 - My song. Off by default. Its only switch is here."),
      "ui-options.txt:titleVersion" },
    // round 191u (round 3, items c4 and f1): notices, on by default, off in FL-exact
    { "tips.layoutSuggest", TR_NOOP ("Windows"), TR_NOOP ("Suggest the Clip-launch layout to Ableton Live users (LYNX)"),
      TR_NOOP ("When a Live set is opened, or Live's keys are pressed, in the Pattern or Simple layout, a notice offers the Clip-launch layout; at most twice, a week apart, never while playing. Also its own Don't suggest again, and Help › Show tips and hints."),
      "ui-options.txt:tipsLayoutSuggest" },
    { "tips.didYouKnow", TR_NOOP ("Windows"), TR_NOOP ("\"Did you know\" tips while you work (LYNX)"),
      TR_NOOP ("When what you do shows that one of LYNX's own features would help (a third instrument added: Helix), a notice names it: one tip a session at most, never in the first ten minutes or while playing, and each tip only once. Also No more tips on the tip, and Help › Show tips and hints."),
      "ui-options.txt:tipsDidYouKnow" },
    // issue #501 (round 190yr, ui/Motion.h smoothView): visual only, on by default and in FL-exact (FL's animations glide too)
    { "appearance.smoothView", TR_NOOP ("Appearance"), TR_NOOP ("The wheel's zoom and scroll glide into place"),
      TR_NOOP ("In the Playlist and the Piano roll a notch of the wheel scrolls, and Ctrl+wheel zooms, with a short ease-out instead of a jump, so the eye keeps its place. The Playlist's zoom glides where its window is drawn with the GPU (elsewhere it jumps, to keep drawing light). Off: both jump at once. Also switched off, with every other interface animation, by Settings › General › Animations."),
      "ui-options.txt:smoothView" },
    // round 190yl (K-animation 93d429, ui/Motion.h panelFade): visual only, on by default; FL shows a docked panel at once
    { "appearance.panelFade", TR_NOOP ("Appearance"), TR_NOOP ("Panels fade in and out (LYNX)"),
      TR_NOOP ("A docked panel (Channel rack, Mixer, Piano roll...) fades in or out in a tenth of a second when it opens or closes. FL Studio shows and hides it at once. Also switched off, with every other interface animation, by Settings › General › Animations."),
      "ui-options.txt:panelFade" },
    // issue #422 (round 190xm, ui/Theme.h colour::areas): visual only, on by default
    { "appearance.areaTones", TR_NOOP ("Appearance"), TR_NOOP ("Each area keeps a tone of its own (LYNX)"),
      TR_NOOP ("The top bar gets a baked-in band, the Browser a slightly deeper, cooler tint behind its names, the Mixer a deeper well with a lit top edge, and the title strips of plugin windows a cool tone for instruments and a warm one for effects, so the areas stand apart. Worked out from the theme's colors; Settings › Theme's area dots set an area's own color. Off: one surface everywhere. Its only switch is here."),
      "ui-options.txt:areaTones" },
    // issues #376 / #377 (round 190xm, core/ClipCues.h): visual only, on by default
    { "playlist.channelVolumeCue", TR_NOOP ("Playlist"), TR_NOOP ("Clips say when their channel is at -inf dB (LYNX)"),
      TR_NOOP ("An audio clip whose channel's volume is all the way down shows \"(channel at -inf dB)\" after its name, so a clip that stays silent shows why. FL Studio has no such cue. Its only switch is here."),
      "ui-options.txt:channelVolumeCue" },
    { "playlist.insertSoloCue", TR_NOOP ("Playlist"), TR_NOOP ("Show a Mixer solo that no Playlist track shows (LYNX)"),
      TR_NOOP ("When an insert is soloed in the Mixer and no Playlist track is linked to it, a tag in the Playlist's top-right corner names it: everything else is silent. FL Studio has no such tag. Its only switch is here."),
      "ui-options.txt:insertSoloCue" },
    // issue #498 (round 190xm, core/WorkClock.h): FL's working time counts all the time the project is open (REA 167g)
    { "files.workTimeActive", TR_NOOP ("Files"), TR_NOOP ("Working time counts only while you work (LYNX)"),
      TR_NOOP ("Project info's working time stops while LYNX is in the background and after 5 minutes without a click, a key or playback. Off, as in FL Studio: it counts all the time the project is open. Its only switch is here."),
      "ui-options.txt:workTimeActive" },
    // round 190yw (audit F-midiLearn:6.0:814d4a, core/InputExtras.h); round 193a (issue #497): the MIDI one on by default,
    // the key one its own switch and off (a mapped key takes a plain key from FL's)
    { "midi.mapModesPattern", TR_NOOP ("Controllers"), TR_NOOP ("MIDI Map Mode in the Pattern layout (LYNX)"),
      TR_NOOP ("Options › MIDI Map Mode maps MIDI controls to buttons and controls, as in the Clip-launch layout. No key of FL Studio's changes. Its only switch is here."),
      "ui-options.txt:mapModesPattern" },
    { "midi.keyMapPattern", TR_NOOP ("Controllers"), TR_NOOP ("Key Map Mode in the Pattern layout (LYNX)"),
      TR_NOOP ("Options › Key Map Mode maps computer keys to buttons and controls, as in the Clip-launch layout. A key you map no longer does what it does in FL Studio. Its only switch is here."),
      "ui-options.txt:keyMapPattern" },
    // round 190yw (audit F-typingKeyboard:3.0:b5a415): off by default (C and V are notes of FL's typing keyboard)
    { "typing.velocityKeys", TR_NOOP ("Controllers"), TR_NOOP ("C and V set the typing keyboard's velocity (LYNX)"),
      TR_NOOP ("While the typing keyboard plays notes, C lowers and V raises their velocity in steps of 20, as Ableton Live's computer keyboard does; those two keys then play no note. Its only switch is here."),
      "ui-options.txt:typingVelocityKeys" },
    // round 190yw (audit J-undo:3.0:648480, core/InputExtras.h): on by default (two menu items, no FL gesture changes)
    { "pianoRoll.undoItems", TR_NOOP ("Piano Roll"), TR_NOOP ("Undo in the Piano roll's Edit menu (LYNX)"),
      TR_NOOP ("The Piano roll's Edit menu starts with the main Edit menu's Undo and Undo backwards (Undo and Redo in the Clip-launch and Simple layouts). FL Studio has them only in its main Edit menu: switch this off for FL's Piano roll menu. Its only switch is here."),
      "ui-options.txt:pianoRollUndoItems" },
    // issue #533 (round 191j, core/InputExtras.h): on by default (FL does nothing with these keys while a menu is open)
    { "menus.shortcutsClose", TR_NOOP ("Editing"), TR_NOOP ("Shortcuts work while a menu is open (LYNX)"),
      TR_NOOP ("A shortcut with Ctrl, Alt or Cmd, or a function key, pressed while a menu or a right-click menu is open closes the menu and runs, as in most apps. Off, as in FL Studio: the open menu keeps those keys and nothing happens. Its only switch is here."),
      "ui-options.txt:menuShortcutsClose" },
    // round 190zb (audit F-captureMidi:4.0:75b034, core/CaptureCue.h): on by default (a dot only, no gesture)
    { "record.captureReady", TR_NOOP ("Recording"), TR_NOOP ("Dot on Record when Capture MIDI has notes (LYNX)"),
      TR_NOOP ("A small dot on the Record button shows that notes were played without recording since the last Capture MIDI, as Ableton Live lights its Capture button. FL Studio has no such dot: switch this off for FL's look. Its only switch is here."),
      "ui-options.txt:captureReadyCue" },
    // round 190zb (audit F-stepEdit:1.0:b1136e, core/StepEdit.h): off by default (Number pad 1-9 select patterns in FL)
    { "stepEdit.lengthKeys", TR_NOOP ("Recording"), TR_NOOP ("Number pad keys set the step edit length (LYNX)"),
      TR_NOOP ("While Step edit is on and the transport is stopped, Number pad 1 to 7 set the step to a whole, half, quarter, 8th, 16th, 32nd or 64th note, and Number pad 0 gives the toolbar snap back, as Logic's step input. Off, as in FL Studio: the step is the snap and those keys select patterns. Its only switch is here."),
      "ui-options.txt:stepEditLengthKeys" },
    // round 190zb (audit F-metronome:3.0:795ee0, core/MetronomeVoice.h clickAt): off by default (changes what is heard)
    { "metronome.accents", TR_NOOP ("Transport"), TR_NOOP ("Metronome accents and subdivisions (LYNX)"),
      TR_NOOP ("The metronome button's right-click menu gets Subdivisions (eighths, triplets, sixteenths between the beats, at half level) and Accents (any beats of the bar play the accented click). Off, as in FL Studio: only the bar's first beat is accented. Its only switch is here."),
      "ui-options.txt:metronomeExtras" },
    // round 190zb (audit F-midiLearn:3.0:7fed7d, core/MidiLearnDetect.h): off by default (FL has neither; Live's takeover
    // and the 14-bit / endless detection change what a linked controller does)
    { "midi.valueScaling", TR_NOOP ("Controllers"), TR_NOOP ("Pickup scales the value instead of waiting (LYNX)"),
      TR_NOOP ("With Pickup (takeover mode) on, a knob that is out of step moves the parameter in the same direction, scaled so both reach the end together, as Ableton Live's Value Scaling. Off, as in FL Studio: the knob does nothing until it reaches the parameter's value. Its only switch is here."),
      "midi-settings.txt:valueScaling" },
    { "midi.learnDetect", TR_NOOP ("Controllers"), TR_NOOP ("MIDI learn detects 14-bit and endless controllers (LYNX)"),
      TR_NOOP ("For two seconds after a link is learned, LYNX watches the controller: a 14-bit pair (CC 0-31 with the CC 32 higher) moves the control in 16384 steps, and an endless encoder moves it up and down in steps instead of jumping. Settings › MIDI › Links shows and changes the kind with a right-click. Its only switch is here."),
      "midi-settings.txt:learnDetect" },
    // round 190zb_c (audit G-audioDecode:6.0:bc876b, core/GaplessMp3.h): off by default (it changes an MP3's timing vs FL)
    { "files.mp3Gapless", TR_NOOP ("Files"), TR_NOOP ("Gapless MP3 (trim encoder delay)"),
      TR_NOOP ("MP3 samples added from now on play without the encoder's delay and the silent header frame, as most players and Ableton Live play them: about 51 ms earlier than in FL Studio, which keeps that delay. Projects already made keep their timing. Its only switch is here."),
      "ui-options.txt:mp3GaplessNew" },
    // round 191s (Discord: a take LYNX "could not create" in Documents, core/WriteBlock.h): on by default, a dialog only
    { "files.explainBlockedWrites", TR_NOOP ("Files"), TR_NOOP ("Explain blocked recordings, saves and exports (LYNX)"),
      TR_NOOP ("On by default: when the system does not let LYNX write a recording, a project or an export, a window says why in plain words and what to do. On Windows it names Controlled folder access (Windows Security › Ransomware protection), the usual cause, and has buttons to open Windows Security or choose another folder. Off: a short message with the reason, as before. Its only switch is here."),
      "ui-options.txt:explainBlockedWrites" },
    { "midi.gamepad", TR_NOOP ("Controllers"), TR_NOOP ("Use a game controller"),
      TR_NOOP ("A game controller plays the transport and can be linked to any control like a MIDI controller. Also on the MIDI page."),
      "midi-settings.txt:gamepad" },
};

// Round 190qx (the owner's "make the options easy"): the page shows the extras grouped by area, in this order (the list
// above is in the order the extras landed, so one area's items are spread over it). A section missing here goes last.
inline constexpr std::string_view sectionOrder[] = { TR_NOOP ("Windows"),     TR_NOOP ("Appearance"),  TR_NOOP ("Toolbar"),     TR_NOOP ("Editing"),     TR_NOOP ("Transport"),
                                                     TR_NOOP ("Playlist"),    TR_NOOP ("Channel Rack"), TR_NOOP ("Piano Roll"),  TR_NOOP ("Mixer"),       TR_NOOP ("Audio editor"),
                                                     TR_NOOP ("Recording"),   TR_NOOP ("Export"),      TR_NOOP ("Files"),       TR_NOOP ("Browser"),     TR_NOOP ("Plugins"),       TR_NOOP ("Device view"),
                                                     TR_NOOP ("Clip-launch workflow"), TR_NOOP ("Simple workflow"), TR_NOOP ("Controllers") };

constexpr int sectionRank (std::string_view section) noexcept
{
    for (int i = 0; i < (int) std::size (sectionOrder); ++i)
        if (sectionOrder[i] == section)
            return i;
    return (int) std::size (sectionOrder);
}

// Round 190qx: the extras that only change what you see (the page draws a small picture of each beside its switch)
inline constexpr std::string_view visualIds[] = { "mixer.loudness",        "mixer.loudnessSimple", "mixer.phase", "mixer.stripInserts",     "playlist.trackInserts", "playlist.sectionsLane",
                                                  "playlist.chordLane",    "playlist.shadeFadedAudio", "pianoRoll.chordHighlight", "simple.projectName",
                                                  "controlBar.liveScale",  "general.hoverValues",    "pianoRoll.songBarsRuler", "mixer.peakValues",
                                                  "mixer.correlation",     "playlist.dimUnselectedTracks", "playlist.darkenMutedTracks", "toolbar.grouped",
                                                  "playlist.sliceHoverLine", "playlist.stretchSpeeds", "playlist.softMiddleLine", "appearance.areaTones",
                                                  "appearance.smoothView" };

constexpr bool isVisual (std::string_view id) noexcept
{
    for (const auto v : visualIds)
        if (v == id)
            return true;
    return false;
}
} // namespace lynx::extras
