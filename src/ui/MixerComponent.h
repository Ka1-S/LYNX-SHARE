#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/ExportOptions.h"
#include "core/MeterBallistics.h"
#include "core/MixerLayout.h"
#include "ui/DemoMode.h"
#include "ui/AccessibilityLynx.h" // (round 190zg-b, K-a11yScreenReader d5a8e4)
#include "ui/MenuKey.h" // (round 190yv, a11yKeyboard 4d044a)
#include "core/MixerOps.h"
#include "core/StripInserts.h"
#include "engine/AudioEngine.h"
#include "ui/TimerWhileShowing.h"
#include "ui/FrameTicker.h"
#include "ui/HintBar.h"
#include "ui/SlotCopyDrag.h"
#include "ui/ValueControl.h"
#include "ui/Icons.h" // round 190vt (the title bar's +)

namespace lynx
{
// The built-in effects offered in the slot menus and the quick-add palette, in menu order.
const std::vector<EffectKind>& addableEffects();
// The FL engines among them need the user's FL installation (core/NativeEngines.h, round 142): whether one can be
// added here, its menu name ("(beta)", "(requires FL Studio)") and a new slot (nullopt = not available here)
bool addableEffectAvailable (EffectKind kind);
// One of FL Studio's own effects (by its FL name, even when LYNX made it): the plugin menus file it under FL's category
// (round 170b); LYNX's own effects go under "LYNX SHARE".
bool isFlEffect (EffectKind kind);
juce::String addableEffectName (EffectKind kind);
std::optional<EffectSlot> newAddableEffect (EffectKind kind, double bpm = 120.0);

// FL's mixer track state (Mixer track menu › File, REA round 143), in LYNX's .lynxtrack format: load onto `track`
// (or, with `asNewInsert`, onto a new insert after it, named after the state), save `track`'s state.
bool loadMixerTrackState (AudioEngine& engine, int track, const juce::File& file, bool asNewInsert);
bool saveMixerTrackState (AudioEngine& engine, int track, const juce::File& file);

// FL's mixer presets (REA round 167q): FL's own (.fst of Data\Patches\Mixer presets and Documents\Image-Line\FL
// Studio\Presets\Mixer presets) and LYNX's states (.lynxtrack of Documents\LYNX\Mixer states), all read here.
namespace mixerpresets
{
// The folders FL lists (user's first, then FL's factory one) and LYNX's states folder; only the existing ones.
juce::Array<juce::File> folders();
// Every preset of these folders (subfolders too), sorted by name as FL's File › States list.
juce::Array<juce::File> all();
bool isMixerPreset (const juce::File& file); // .lynxtrack, or an .fst holding a mixer track
// The preset as a track state (FL's: converted, name "" when it has none); nullopt if unreadable.
std::optional<MixerTrack> read (const juce::File& file);
// FL's load (FUN_012a7440): onto every track of `tracks` (one undo step); routing, input, monitoring and arm stay.
bool loadOnTracks (AudioEngine& engine, const std::vector<int>& tracks, const juce::File& file);
// FL's "Insert from state" (a new insert at `at`) and "Add from state" (`at` = the end): the new track, or -1.
int insertTrack (AudioEngine& engine, int at, const juce::File& file);
} // namespace mixerpresets

// External audio input of the inserts (REA_rodada88): FL's "Audio input source" of a mixer track.
namespace mixerinput
{
// Opens Settings > Audio (the main window sets it).
extern std::function<void()> openAudioSettings;
// The insert's input menu: (none), the open device's stereo pairs and single channels, the monitoring mode and
// "Audio settings...". Opens the device input first when it is closed. `chosen` runs after a source is picked.
void showMenu (AudioEngine& engine, int track, juce::Component* target, std::function<void()> chosen = {});
// The arm switch: disarms, or arms at once — also an insert without an input source, as FL 2026 does.
void toggleArm (AudioEngine& engine, int track, juce::Component* target);
// FL's right-click on the arm switch (round 167a [SHOT s20–s27]): a Save dialog "Record <insert> to" (the recordings
// folder, "<project>_<date time>_<insert>.wav"); the file chosen becomes the insert's record-to file and arms it.
void chooseRecordTo (AudioEngine& engine, int track);
// The arm switch's hint: FL's "Record to: <file>" when the insert has one, then what the switch does.
juce::String armHint (const AudioEngine& engine, int track);
// Explains a recording problem to the user, with a way to Settings > Audio when it is about the device.
void explain (const AudioEngine::RecordingNotice& notice);
} // namespace mixerinput

// Hardware output targets (REA round 156; LYNX extra): an insert can also go straight to device outputs, a stereo
// pair or one channel alone (mono: sum / left / right). Optional: by default inserts reach the device via the Master.
namespace mixeroutput
{
// "(none)", "Out 1 - Out 2", "Out 3 (mono)", "... (missing)" — translated. `compact`: the strip badge ("→ 3 m").
juce::String label (const AudioEngine& engine, int track, bool compact = false);
// Whether the track has a target other than its default (inserts: any target; Master: not the first pair).
bool isCustom (const AudioEngine& engine, int track);
// The output target menu of a track.
void showMenu (AudioEngine& engine, int track, juce::Component* target, juce::Rectangle<int> screenArea);
// Issue #289 (round 190ya): the strip badge's text: the hardware target (label, compact) and / or the Master channel the
// route to the Master lands on (the speaker: "C", "Ls-Rs"); empty when both are the defaults.
juce::String badge (const AudioEngine& engine, int track);
// "Stereo" (translated), "5.1", "7.1", "7.1.4"
juce::String layoutText (int channels);
// The Master's "Channels (LYNX)" items: Stereo / 5.1 / 7.1 / 7.1.4 and "Fold down to stereo for monitoring".
void addMasterChannelsItems (juce::PopupMenu& menu, AudioEngine& engine);
// An insert's "To Master channel (LYNX)" submenu.
juce::PopupMenu masterChannelMenu (AudioEngine& engine, int track);
// The 5.1 / 7.1 helper's submenu for the mixer track menu: the selected inserts (or `track` and the next ones).
juce::PopupMenu surroundBedMenu (AudioEngine& engine, int track, const std::vector<int>& selection);
} // namespace mixeroutput

// Mixer options (round 163): Options › Mixer and the mixer track menu's "Mixer" section.
namespace mixeroptions
{
// Called after an option kept in ui-options.txt changed (the main window saves the file).
extern std::function<void()> changed;
// Shows or hides the unused inserts in the mixer (the main window points it at its mixer).
extern std::function<void (bool)> setShowUsedOnly;
// Shows or hides the loudness panel beside the Master and starts or stops its measurement (round 190am).
extern std::function<void (bool)> setShowLoudness;
// The same for the Simple layout's own switch (round 190y1, on by default).
extern std::function<void (bool)> setShowLoudnessSimple;
// Shows or hides the phase panel beside the Master (round 190y1) and starts or stops its tap.
extern std::function<void (bool)> setShowPhase;
// Shows or hides the insert effects list on the strips (issue #154 part 2, round 190io).
extern std::function<void (bool)> setShowStripInserts;
// Shows or hides the peak values / correlation bars under the meters (round 190qh; Settings › LYNX extras, rollup 0.1.32).
extern std::function<void (bool)> setShowPeakValues, setShowCorrelation;
// Opens the Export window for these inserts only (FL's "Render armed / selected tracks to wave file(s)"; the main
// window sets it, with the project's folder and name). `done` (optional) runs once the files are written.
extern std::function<void (std::vector<int>, std::function<void (const std::vector<juce::File>&, const exportopts::Options&)> done)> renderTracks;
// The Playlist's tools paint this audio clip channel (FL after a track render; round 190ri; the main window sets it).
extern std::function<void (int)> pickAudioClip;
// Selects these Playlist tracks and scrolls the first into view (FL's "Select › Channels and playlist tracks routed to
// this track", round 190fl; the main window points it at its Playlist).
extern std::function<void (std::vector<int>)> selectPlaylistTracks;
// The items: this project's clean mixer, show only used inserts, remove unused inserts at the end and — with
// `newProjects` — the new-project choices (inserts, Master chain, clean mixer, Playlist tracks).
void addItems (juce::PopupMenu& menu, AudioEngine& engine, bool newProjects);
// The "Mix snapshots (LYNX)" submenu (round 190hp, core/MixSnapshots.h): Take snapshot, Compare A/B, then each snapshot
// (Recall, Update to the current mix, Rename..., Delete; ticked while the mix is that snapshot).
juce::PopupMenu snapshotsMenu (AudioEngine& engine);
} // namespace mixeroptions

// FL-style mixer: one compact vertical strip per track (Master first).
//  - header: record arm, number, name (once), effect count; drag it sideways to reorder inserts
//  - pan, stereo separation and fader: the shared control contract (ui/ValueControl.h): drag
//    (Ctrl: fine), wheel, Alt/middle-click or double-click resets, right-click: type value / reset /
//    automation; the value shows next to the mouse while dragging
//  - green LED = mute (click), "S" = solo; stereo peak meters with peak hold and a clip latch
//    (click the meter to clear it)
//  - clicking a strip selects it; right-click opens the menu (rename, route the selected
//    inserts to this track); "+" at the end adds an insert
//  - routing lane at the bottom: with an insert selected, every other strip shows a send switch
//    (click toggles the send from the selected insert; right-click: send only / sidechain), a send
//    level knob when the send is on, and wires show where the selected insert goes (red) and what
//    feeds it (blue)
class EffectsPanel;

class MixerStrips final : public juce::Component,
                          public ui::HintSource,
                          public ui::QuickTipSource,
                          public juce::DragAndDropTarget,
                          public slotdrag::Target,
                          private juce::ChangeListener
{
public:
    // Issue #370 (round 190ua): an effect dragged from a slot (FL's "Save preset as..." in its menu, or the LYNX extra's
    // slot name) onto a strip, in every layout (Extra large's slot list too): a copy in the insert's first free slot
    // (core/SlotCopy.h); the insert is selected and onSlotCopied (the Mixer) opens the copy's window.
    std::pair<int, int> slotDropAt (juce::Point<int> local) const override;
    void slotDropped (const slotdrag::Payload& payload, juce::Point<int> local) override;
    std::function<void (int track, int index)> onSlotCopied;
    explicit MixerStrips (AudioEngine& engine);
    ~MixerStrips() override;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    ui::Hint hintAt (juce::Point<int> position) override;
    juce::String quickTipAt (juce::Point<int> position, juce::Rectangle<int>& target) const override; // (round 192a2)

    void updateSize();
    void setVisibleHeight (int height);

    int getSelectedTrack() const noexcept { return selected; }
    // The level a track's meter shows now, 0..1 (side 0 left, 1 right; round 183a: the Device View reads it while the
    // strips are on screen instead of taking the peaks they need).
    float shownLevel (int track, int side) const noexcept
    {
        const auto i = (std::size_t) (track * 2 + side);
        return track >= 0 && (side == 0 || side == 1) && i < levels.size() ? levels[i].level : 0.0f;
    }
    void selectTrack (int track);
    int neighbourOf (int delta) const; // #225 (round 190nq): FL's Left / Right
    std::function<void (int)> onSelectionChanged;

    // An effect dragged from the Browser's Plugin database onto a strip (round 162): it goes into that insert.
    std::function<void (int, EffectSlot)> onEffectDropped;
    // A generator dragged onto a strip: a new channel routed to that insert.
    std::function<void (int, ChannelDef)> onInstrumentDropped;
    bool isInterestedInDragSource (const SourceDetails& details) override;
    void itemDropped (const SourceDetails& details) override;
    // Round 190wt (audit W3 C-mixer C01, K-feedback): the strip a Browser / picker drag would land on is outlined while
    // the drag is over it (FL's Channel Rack and Live's tracks mark their drop target; the Mixer marked none)
    void itemDragEnter (const SourceDetails& details) override { itemDragMove (details); }
    void itemDragMove (const SourceDetails& details) override;
    void itemDragExit (const SourceDetails&) override { setDropHover (-1); }
    void paintOverChildren (juce::Graphics& g) override;
    int dropHoverForCheck() const noexcept { return dropHover; }

    // Multi-selection (docs/WORKFLOW_FL.md P2, M1; FL's own, round 170b): Ctrl+click or Ctrl+drag across strips selects
    // a range, Ctrl+Shift adds or removes it, Shift+click selects a range (LYNX); selected faders and pans move together
    // and the route arrow routes them all. Always contains the selected track.
    const std::vector<int>& getSelection() const noexcept { return selection; }
    void setSelection (std::vector<int> tracks, int primary);
    bool moveSelected (int delta);           // Alt+Left/Right
    void linkSelectedChannels (bool startingHere); // Ctrl+L / Ctrl+Shift+L
    void selectLinkedChannels();             // Alt+L
    // FL's "Delete" (round 186c): the confirmation "Delete tracks" (with "Remember my choice"), then, when a Playlist
    // audio / instrument track is linked to one of them, "Delete tracks and channels" / "Unlink tracks and channels"
    void deleteTracks (std::vector<int> tracks);
    void deleteSelectedTracks() { deleteTracks (selection); }
    // FL's Mixer menu › "Trim unused tracks" (round 190jv, REA FUN_012a6920): "Remove unused tracks" with the two
    // choices, then "This will delete N unused mixer track(s). Are you sure?" (Remember my choice: Manage messages ›
    // "Trim unused mixer tracks"); one undo step. Nothing is asked when no track is unused.
    void trimUnusedTracks();
    // The insert's right-click menu (FL's mixer track menu, REA rounds 115/134/143); public for --snapshot and tests.
    juce::PopupMenu buildMenu (int track);
    juce::PopupMenu buildSendMenu (int track); // the route arrow / send knob menu from the selected track to `track`
    // runs the selected track's menu item whose caption (before any "\t" key text) is `caption` (translated): the
    // Mixer's menu keys (round 167k: FL's F2, S, Alt+R, Shift+Alt+R) do exactly what the menu does. False when absent
    // or disabled.
    bool runMenuItem (const juce::String& caption);

    // Mixer menu › "Show only used inserts" (round 163; ui-options.txt "mixerUsedOnly"): inserts nothing uses
    // (Song::insertInUse) take no room; "+" brings back the first unused insert before adding one.
    // Round 190am: the selected inserts and any insert whose meter moves always show (mixerops::hiddenUnusedInserts).
    static inline bool showUsedOnly = false;
    // Round 190lr (DF-60): FL's Mixer menu › View › "Waveforms" (Alt+W; ui-options.txt "mixerWaveforms", off by default):
    // each strip's meter well shows the recent block peaks as a waveform that scrolls down (the newest at the top, about
    // 70 px a second as FL; capture fl-mixer-meterwave.png), the left channel left of the middle, the right one right
    static inline bool meterWaveforms = false;
    void setMeterWaveforms (bool on);
    // Mixer menu › "Loudness meter beside the Master (LYNX)" (round 190am; ui-options.txt "mixerLoudness"; off = FL's
    // mixer, and nothing is measured): a narrow panel right of the Master with the short-term and integrated loudness
    // (LUFS) and the true peak (dBTP) of the Master's output, and a Reset button (core/MasterLoudness.h).
    static inline bool showLoudness = false;
    void setShowLoudness (bool on);
    // Round 190y1 (pro audit C34, the owner's decision; extras-default-on: Simple isn't FL): the same panel in the Simple
    // layout has its own switch, ON by default (ui-options.txt "mixerLoudnessSimple", Settings › LYNX extras
    // "mixer.loudnessSimple"); showLoudness stays the Pattern and Clip-launch layouts' switch (off = FL's mixer).
    static inline bool showLoudnessSimple = true;
    void setShowLoudnessSimple (bool on);
    static bool loudnessOn() noexcept; // the switch of the layout shown now
    void applyLoudness();              // the measurement and the panel follow loudnessOn() (also after a layout switch)
    // Round 190y1 (pro audit C35, the owner's decision; a LYNX extra, off by default: FL's Master has no such meter): the
    // Mixer menu's "Phase meter beside the Master (LYNX)" (ui-options.txt "mixerPhase"; Settings › LYNX extras
    // "mixer.phase"): a narrow panel right of the Master (and of the loudness panel) with the stereo correlation of the
    // Master's output (-1 ... +1, a number and a bar) and, with its goniometer button lit ("mixerGoniometer", on by default), a
    // goniometer of the same signal. Nothing is measured while it is off or not on screen (core/MasterScope.h); it
    // repaints only while it shows a change.
    static inline bool showPhase = false;
    static inline bool phaseGoniometer = true;
    void setShowPhase (bool on);
    void setPhaseGoniometer (bool on);
    juce::Rectangle<int> phaseArea() const noexcept;      // the panel's plate; empty while it is off
    juce::Rectangle<int> phaseScopeArea() const noexcept; // the goniometer's square (empty: no room, or its view is off)
    void feedPhaseForSnapshot (const float* left, const float* right, int n); // (--snapshot / checks: no audio runs)
    // Round 190qh (LYNX extras, off by default: on in rollup 0.1.32 steps 2-4, off again since round 190ro — together
    // they make every strip's fader and meter 19 px shorter, so FL's 0 dB spot and dB per pixel move, and the bars cost
    // +1.6 % a playhead column; ui-options.txt "mixerPeakValues" / "mixerCorrelation"): View › "Peak
    // values under meters" (D2-VF5: each strip's highest peak since a reset, in dBFS, in a box under its meter; a click
    // resets it, Alt+click every one) and View › "Correlation bars" (D2-MX3: the stereo correlation of each strip's
    // output, −1 … +1, a thin bar under its meter; summed from the meters' tap only while shown)
    static inline bool showPeakValues = false;
    static inline bool showCorrelation = false;
    static constexpr int correlationRowHeight = 6, peakRowHeight = 13;
    static int extrasHeight() noexcept { return (showCorrelation ? correlationRowHeight : 0) + (showPeakValues ? peakRowHeight : 0); }
    void setShowPeakValues (bool on);
    void setShowCorrelation (bool on);
    // Round 190qh (D2-MX2): every meter's clip latch and peak hold (and the peak values) back to nothing (Alt+click on a
    // meter, the Mixer menu's View)
    void resetAllMeters();
    // Round 190qh (D2-MX1, D2-MX8; LYNX extras): Studio One's "un-solo all / restore", "un-mute all / restore", and the
    // selected insert's input monitoring on / off (the key map's mixer.unsoloAll / unmuteAll / inputMonitoring and the
    // title bar's S / M chips). The memories last for the session.
    static inline mixerops::SwitchMemory soloMemory, muteMemory;
    void unsoloAllOrRestore();
    // Round 190vt (QW-F12): FL's Mixer title bar "+" (AddTrackAfterSelectedBtn, "Add a new track after the selected track"): a
    // blank insert right after the selected one, selected and shown; its right-click menu (FL's AddMixerTracksMenu without
    // "Increase number of tracks to...", which FL hides for this button) adds there too. False when the Master or the Current
    // track is selected, or the Mixer is full.
    bool canAddTrackAfterSelected() const;
    bool addTrackAfterSelected();
    void showAddAfterSelectedMenu (juce::Component* target);
    void unmuteAllOrRestore();
    void toggleInputMonitoring();
    std::function<void()> onSwitchesChanged; // a solo or mute changed (the title bar's chips repaint)
    // (round 190qh) for the shot route and tests: a strip's peak value box and correlation bar ({} while off)
    juce::Rectangle<int> peakValueAreaForSnapshot (int track) const { return peakValueArea (track); }
    juce::Rectangle<int> correlationAreaForSnapshot (int track) const { return correlationArea (track); }
    float shownCorrelation (int track) const noexcept
    {
        return (std::size_t) track < correlation.size() ? correlation[(std::size_t) track] : 0.0f;
    }
    float heldPeak (int track) const noexcept { return (std::size_t) track < peakHeld.size() ? peakHeld[(std::size_t) track] : 0.0f; }
    void setCorrelationForSnapshot (int track, float value); // (the shot route: a value without audio)
    void setPeakForSnapshot (int track, float gain)
    {
        if (track < 0)
            return;
        if ((std::size_t) track >= peakHeld.size())
            peakHeld.resize ((std::size_t) track + 1, 0.0f);
        peakHeld[(std::size_t) track] = gain;
        repaint();
    }
    void latchClipForSnapshot (int track)
    {
        for (int ch = 0; ch < 2; ++ch)
            if (const auto i = (std::size_t) track * 2 + (std::size_t) ch; i < levels.size())
            {
                levels[i].clipped = true;
                levels[i].peak = 1.2f;
            }
        repaint();
    }
    bool clipLatchedForSnapshot (int track) const
    {
        const auto i = (std::size_t) track * 2;
        return i + 1 < levels.size() && (levels[i].clipped || levels[i + 1].clipped);
    }
    juce::Rectangle<int> faderAreaForSnapshot (int track) const { return faderArea (track); }
    // Mixer menu › "Insert effects on the strips (LYNX)" (issue #154 part 2, round 190io; ui-options.txt
    // "mixerStripInserts"; off by default = FL's Mixer): each strip lists its insert's effects under its header band, the
    // linked track headers' list (core/StripInserts.h, core/TrackInserts.h) with the same edits.
    static inline bool showStripInserts = false;
    void setShowStripInserts (bool on);
    juce::Rectangle<int> stripInsertsForSnapshot (int track) const { return insertsArea (track); }
    // FL's Extra large list (round 190jd): the used slots' names at the strip's foot, 23 px rows, while the LYNX view
    // above is off (core/StripInserts.h flListShown)
    static bool flInsertList() noexcept { return stripinserts::flListShown (layout, showStripInserts); }
    static stripinserts::Geometry insertsGeometry() noexcept { return flInsertList() ? stripinserts::flExtraLarge : stripinserts::lynxView; }
    juce::Rectangle<int> routeArrowForSnapshot (int track) const { return arrowArea (track); }
    void resetLoudness();
    void refreshLoudnessForSnapshot() { loudnessShown = engine.getMeters().loudness.read(); repaint(); } // (--snapshot: no frames run)
    juce::Rectangle<int> loudnessArea() const noexcept; // the panel's plate; empty while it is off
    // Mixer menu › "Keep links to deleted inserts, greyed (LYNX)" (round 186c, pain point 1; ui-options.txt
    // "mixerKeepLostLinks"; off = FL): Delete keeps each send into a deleted insert as a greyed MixerTrack::lostSends link.
    static inline bool keepLostLinks = false;
    // Mixer menu › "Mixer groups follow the Playlist (LYNX)" (round 186c, pain point 4; ui-options.txt
    // "mixerFollowPlaylist"; off by default): mixerops::followPlaylistGroups runs after every edit that changes them.
    static inline bool followPlaylist = false;
    bool isHidden (int track) const noexcept { return track > 0 && track < (int) hidden.size() && hidden[(std::size_t) track]; }
    // --mixer221shot190ng (issue #221): "+" bringing back an unused insert, and the strips laid out again
    void revealForTest (int track) { revealed.insert (track); updateSize(); selectTrack (track); }
    void layoutForTest() { updateSize(); }

    // FL's "Mixer layout" (issue #52, REA round 168h; ui-options.txt "mixerLayout", per user like FL's FXViewMode):
    // the strip widths and arrangement of every mixer view (core/MixerLayout.h).
    static inline mixerlayout::Layout layout = mixerlayout::defaultLayout;
    static const mixerlayout::Spec& spec() noexcept;
    void setLayout (mixerlayout::Layout newLayout);
    std::function<void()> onLayoutChanged; // the main window saves ui-options.txt
    int widthOf (int track) const noexcept { return stripWidthOf (track); }
    // x of a strip (`track` == the number of tracks: the "+" button), after the docks and separators (round 146a)
    int stripLeft (int track) const noexcept { return stripX (track); }

    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    // --uiperf (round 173f): where a fader drag starts (the fader's rail, strip coordinates)
    juce::Rectangle<int> faderRailForSnapshot (int track) const { return faderRail (track); }
    juce::Rectangle<int> muteAreaForSnapshot (int track) const { return muteArea (track); }   // round 190kn
    juce::Rectangle<int> meterAreaForSnapshot (int track) const { return meterArea (track); } // round 190kn
    // round 190pl (--demo cells of mixer.strips): the fader's cap where it is now, the pan knob, the solo switch
    juce::Rectangle<int> faderCapForSnapshot (int track) const { return tipArea (Part::fader, track); }
    juce::Rectangle<int> panAreaForSnapshot (int track) const { return panArea (track); }
    juce::Rectangle<int> stereoAreaForSnapshot (int track) const { return stereoArea (track); } // (round 192b)
    juce::Rectangle<int> soloAreaForSnapshot (int track) const { return soloArea (track); }
    juce::Rectangle<int> headerAreaForSnapshot (int track) const { return headerArea (track); }
    juce::String nameShownForSnapshot (int track) const; // (round 190ye: the strip name as drawn, middle ellipsis included)
    juce::Rectangle<int> armAreaForSnapshot (int track) const { return armArea (track); } // (round 190rj: the automation mode's row 8)
    juce::Rectangle<int> effectSlotsIconForSnapshot (int track) const { return effectSlotsIcon (track); } // (round 190tm, #361)
    juce::Rectangle<int> currentPlugIconForSnapshot() const { return currentPlugIcon(); } // (round 190to)
    juce::Rectangle<int> currentArmAreaForSnapshot() const { return currentArmArea(); }   // (round 190to)
    juce::Rectangle<int> insertsAreaForSnapshot (int track) const { return insertsArea (track); } // (round 190to)
    juce::Rectangle<int> latencyIconForSnapshot (int track) const { return latencyIcon (track); }         // (round 190tm, #361)
    // round 190lr (--details190lrshot): one display frame at `nowMs` (the Waveforms view's rows, the meters), the
    // polarity / swap icons and the strip part under a point
    bool frameForSnapshot (double nowMs) { return liveFrame (nowMs); }
    juce::Rectangle<int> invertIconForSnapshot (int track) const { return invertIcon (track); }
    juce::Rectangle<int> swapIconForSnapshot (int track) const { return swapIcon (track); }
    void stepHeldRail(); // one step of the rail press being held (also called by --selftest, without the timer)
    // --uiperf: how many repaints spoiled the strips' picture and how often it was drawn again, since the last call
    std::pair<int, int> cacheCountersForPerf() noexcept { return { std::exchange (pictureInvalidations, 0), std::exchange (pictureRefills, 0) }; }
    // --uiperf "mixer scroll" (round 190my): the point nearest `preferred` (this component's coordinates, same row first)
    // where the wheel scrolls the strips — a strip's blank body, not a control (FL's Current strip moved every strip
    // right, so the Mixer's centre landed on a control and turned it), inside `within` (the part on screen). `preferred`
    // itself when none is found.
    juce::Point<int> wheelScrollPointForPerf (juce::Point<int> preferred, juce::Rectangle<int> within) const;

private:
    enum class Part { none, pan, stereo, fader, meter, mute, solo, route, send, header, body, add, arm, input, fold, tab, inserts, invert, swap, effectSlots, latency };

    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    int stripX (int track) const noexcept;
    // FL's docks and separators (REA round 146a): the strips' x in display order (left block, middle, right), the
    // x of each gap between two dock blocks and of each separator line
    void layoutStrips();
    std::vector<int> stripXs;                                    // layout x (before pinning)
    std::vector<bool> hidden;                                    // per track: not shown (unused, "Show only used inserts")
    static constexpr int hiddenX = -100000;
    std::set<int> revealed;                                      // unused inserts shown anyway (added with "+", selected, or receiving audio)
    void keepSelectionShown();                                   // "Show only used inserts": the selection never hides
    // the loudness panel (round 190am): its layout x (hiddenX while off), what it shows now and its hover state
    static constexpr int loudnessWidth = 58;
    int loudnessX = hiddenX;
    MasterLoudness::Reading loudnessShown;
    // the phase panel (round 190y1): its layout x, the correlation shown (smoothed), the goniometer's points this frame
    static constexpr int phaseWidth = 76;
    int phaseX = hiddenX;
    float phaseCorrelation = 0.0f, phaseEnvelope = 0.0f;
    bool phaseHeard = false; // (any sound in the last frame: the goniometer shows points)
    int phaseShownPx = 0;
    juce::String phaseShownText;
    std::vector<juce::Point<float>> phasePoints; // (-1..1 in the square, x = side, y = mid)
    std::vector<float> phaseLeft, phaseRight;     // (the frames read this tick)
    bool phaseButtonHovered = false;
    juce::Rectangle<int> phaseBarArea() const noexcept;
    juce::Rectangle<int> phaseButtonArea() const noexcept;
    void paintPhasePanel (juce::Graphics& g) const;  // the plate, caption, bar well and scale, button (kept in the picture)
    void paintPhaseValues (juce::Graphics& g) const; // the number, the bar and the goniometer (drawn over the picture)
    void takePhaseFrames (const float* left, const float* right, int n, double elapsedMs);
    void advancePhase (double elapsedMs, juce::Rectangle<int>& dirty, bool showing);
    void showPhaseMenu();
    bool loudnessResetHovered = false;
    juce::Rectangle<int> loudnessResetArea() const noexcept;
    // the N-channel Master's channels (round 190ya, issue #289): a panel after the Master's other panels while the Master
    // has more than 2 channels (Song::masterChannels), one bar per channel; its layout x, channel count and levels
    int bedX = hiddenX;
    int bedChannels = 2;
    bool bedFoldShown = false;
    std::array<meters::PeakHold, 12> bedLevels {};
public:
    static int bedWidthFor (int channels) noexcept { return 18 + channels * 11; }
    void setBedLevelsForSnapshot (const float* peaks, int n) // (checks: no audio runs, no frames)
    {
        for (int k = 0; k < n && k < (int) bedLevels.size(); ++k)
            bedLevels[(std::size_t) k].level = bedLevels[(std::size_t) k].peak = peaks[k];
        repaint();
    }
    juce::Rectangle<int> bedArea() const noexcept;     // the panel's plate; empty while the Master is stereo
    juce::Rectangle<int> bedWellArea() const noexcept; // the bars
private:
    void paintBedPanel (juce::Graphics& g) const;  // the plate, caption, wells and labels (kept in the picture)
    void paintBedValues (juce::Graphics& g) const; // the bars (drawn over the picture)
    void showBedMenu();
    juce::Rectangle<int> loudnessBarArea() const noexcept;
    void paintLoudnessPanel (juce::Graphics& g) const;  // the plate, captions and scale (kept in the picture)
    void paintLoudnessValues (juce::Graphics& g) const; // the numbers and the bar (drawn over the picture)
    void showLoudnessMenu();
public:
    void setShowUsedOnly (bool on)
    {
        showUsedOnly = on;
        revealed.clear();
        updateSize();
        repaint();
    }
private:
    std::vector<std::pair<int, MixerDock>> dockGaps, separatorLines;
    // issue #503 (round 190yv, core/TrackSpacers.h): the visual spacers' bands (x before pinning, dock); empty while the
    // project has none, the extra is off or the layout isn't the Pattern layout
    std::vector<std::pair<int, MixerDock>> spacerBands;
    bool layoutSpaced = false;
    bool spacersShown() const noexcept;
public:
    int spacerBandsForCheck() const noexcept { return (int) spacerBands.size(); } // (round 190yv check)
private:
    int blockStart[3] {}, blockEnd[3] {};                        // each dock block's layout span (0 width = empty)
    int contentWidth = 0;
    // FL keeps the left / right docks in view while the middle scrolls (round 149): the x shift of a dock block
    // for the viewport's current scroll position (0 for the middle block)
    int pinOffset (MixerDock dock) const noexcept;
    MixerDock dockOf (int track) const noexcept;
    void moved() override { repaint(); }
    static constexpr int dockGap = 14, separatorGap = 8;
    int dropHover = -1; // (round 190wt) the strip under a drop, -1 none; == tracks: the "+" button (a new track)
    void setDropHover (int track);
    int stripWidthOf (int track) const noexcept
    {
        return track == 0 || track == currentStrip ? spec().masterWidth : isFoldTab (track) ? foldTabWidth : spec().stripWidth;
    }
    // Folded mixer groups (round 177a): how each strip shows (mixerops::foldView), the tab each hidden member's meter
    // feeds (-1 = none), and the fold chevron of a group's first strip. All empty / unused while no group is folded.
    std::vector<mixerops::FoldShow> foldShow;
    std::vector<int> tabOf;
    std::vector<bool> foldHead;
    static constexpr int foldTabWidth = 20;
    bool isFoldTab (int track) const noexcept { return track > 0 && track < (int) foldShow.size() && foldShow[(std::size_t) track] == mixerops::FoldShow::tab; }
    juce::Rectangle<int> foldArea (int track) const;
    float tabLevel (int track) const noexcept;
    void paintFoldTab (juce::Graphics& g, int track);
    void paintFoldTabLevel (juce::Graphics& g, int track) const;
    // VCA faders (round 177a): their own block left of the Master. A VCA strip goes by a pseudo track index
    // (vcaStrip (i) = -2 - i), so the strips' area helpers place its fader, mute and solo. All empty without a VCA.
    std::vector<int> vcaXs;
    static constexpr int vcaStrip (int i) noexcept { return -2 - i; }
    int vcaAt (int x) const noexcept;
    Part vcaPartAt (int i, juce::Point<int> p) const;
    float vcaMeter (int i, int channel) const noexcept; // the loudest member's level
    float vcaShownLevel (int i) const noexcept;         // the VCA's fader (its automation's value while it plays)
    ui::ValueSpec vcaSpec (int i) const;
    void setVcaLevel (int i, double value);
    void paintVcaStrip (juce::Graphics& g, int i);
    void paintVcaMeter (juce::Graphics& g, int i) const;
    void vcaMouseDown (const juce::MouseEvent& e, int i);
    void showVcaMenu (int i);
    void soloVca (int i);
    ui::Hint vcaHint (int i, juce::Point<int> p) const;
    void repaintVca (int i);
    juce::String vcaNote (int track) const; // a member's fader hint: the VCAs and the level that plays
    int dragVca = -1;
    std::vector<float> vcaLevelsShown, vcaMetersShown;
    // FL's Current (C) track (round 190mv, DF-82; capture 190mr A4 / 190mv A1): a meter-only strip left of the Master
    // (left of the VCAs), always shown; it is the song's Current track (mixerops::currentTrack), made at its first click.
    // Its pseudo index places it; selecting it shows its effect slots ("Current"). The engine's Current track source
    // follows the selection (any other track).
    static constexpr int currentStrip = -1000;
    int currentX = hiddenX;
    bool onCurrentStrip (juce::Point<int> p) const noexcept;
    juce::Rectangle<int> currentMeter() const noexcept;
    void paintCurrentStrip (juce::Graphics& g);
    void paintCurrentMeter (juce::Graphics& g) const;
    void currentMouseDown (const juce::MouseEvent& e);
    ui::Hint currentHint() const;
    // round 190to (FL 2026 live check, raw a02 / a10 / a12): the Current column's icon row: FL's plug, dim and inert (its
    // hint stays "Current"), and "Arm disk recording" (the Current track's arm; FL: "Record to: <project>_<date>_Current.wav").
    // Extra large: the plug only.
    juce::Rectangle<int> currentPlugIcon() const noexcept;
    juce::Rectangle<int> currentArmArea() const noexcept; // (empty: Extra large)
    void publishCurrentSource();
    int selectCurrent(); // makes the Current track if needed and selects it (−1: the mixer is full)
public:
    int currentStripXForSnapshot() const noexcept { return stripX (currentStrip); }
    int selectCurrentForSnapshot() { return selectCurrent(); }
    void deleteTracksForSnapshot (std::vector<int> tracks) { deleteTracks (std::move (tracks)); } // (round 190my)
    juce::Rectangle<int> currentMeterForSnapshot() const noexcept { return currentMeter(); }
private:
    // the strip's rows for the current layout and height (top to bottom)
    struct Rows
    {
        int numberY = 4, iconY = 19, header = 38;        // number, icon, end of the header (with a horizontal name)
        int nameTop = 0, nameHeight = 0;                // the vertical name column (alt layouts: low in the strip)
        int knobsTop = 0, knobsHeight = 0, buttonsTop = 0, buttonsHeight = 0;
        int faderTop = 0, faderBottom = 0, readoutHeight = 0;
        int armY = -1;                                  // the arm button's row under the fader (round 190tm: every layout, FL's icon row)
        int iconsTop = -1;                              // round 190tm (#361): FL's icon row (effect slots, track latency, arm)
        int clockTop = -1;                              // round 190to: the "Track latency" row (Extra large: under the fader, as FL)
        int insertsTop = 0, insertsHeight = 0;          // issue #154 part 2: the insert effects list (0: the view is off)
        int extrasTop = 0;                              // round 190qh: the correlation bar and the peak value box, under the read-out
    };
    Rows rows() const noexcept;
    juce::Rectangle<int> nameArea (int track) const;
    juce::Rectangle<int> iconArea (int track) const;
    // round 190rs (G-06): whether a Playlist audio track is linked to insert `t` (cached per song stamp: the strips
    // repaint at 30 Hz, no scan of every track per frame)
    bool linkedToAudioTrack (const Song& song, int t) const;
    mutable std::vector<char> audioTrackLinks;
    mutable std::uint64_t audioTrackLinksStamp = 0;
    int trackAt (int x) const noexcept;
    Part partAt (int track, juce::Point<int> p) const;
    juce::Rectangle<int> faderArea (int track) const;
    float shownVolume (int track) const; // the fader's value, or its automation's while the song plays (issue #12)
    void repaintAutomatedStrips();
    // the meters, input bars and automated controls, at the display's refresh (round 174e; was a 60 / 30 Hz timer)
    bool liveFrame (double nowMs);
    // The strips kept as a picture of the visible part, with empty meter wells; the levels are drawn over it (round
    // 174e2): a meter frame blits its rows and draws the bars instead of painting the strips under them again. Other
    // repaints (a fader, a name, hover) refresh their area of the picture. LYNX_MIXER_CACHE=0: off.
    class MeterCache;
    bool meterCacheOn = false;
    bool meterRepaintOnly = false; // set around the meters' own repaints: the picture stays valid
    bool cachePainting = false;    // paint() is filling the picture: wells without levels
    int pictureInvalidations = 0, pictureRefills = 0; // what --uiperf reports (see cacheCountersForPerf)
    void paintMeterLevel (juce::Graphics& g, int track, int channel, juce::Rectangle<int> bar) const;
    bool isSilenced (int track) const; // muted, or silenced by a solo / a muted VCA (issue #144)
    void paintMeterLevels (juce::Graphics& g) const; // every meter in the clip, over the picture
    juce::Rectangle<int> nameBars (int track) const; // the thin level bars beside a vertical name (Wide layouts)
    void paintNameBars (juce::Graphics& g, int track) const;
    std::vector<int> sendAutomatedStrips;           // strips whose route knob shows an automated send
    std::uint32_t shownAutomation = 0;
    double lastFrameMs = 0.0;
    std::vector<std::array<float, 3>> automatedShown; // the volume, pan and separation drawn per strip while automated (rounds 174e, 192b)
    std::uint64_t seenPublish = 0;                     // AudioEngine::getPublishCount at the last full refresh
    std::vector<std::array<float, 3>> shownLevels;   // volume, pan, separation per strip then (round 171c)
    std::vector<int> automatedStrips;
    juce::Rectangle<int> panArea (int track) const;
    juce::Rectangle<int> muteArea (int track) const;
    juce::Rectangle<int> soloArea (int track) const;
    juce::Rectangle<int> routeArea (int track) const;
    // FL's route arrow at the strip's foot (round 190io, FM-32; core/MixerRouteArrow.h): the Send switch from the selected
    // track, the selected track's own downward arrow; the "→ n" pill in the routing lane stays (LYNX)
    juce::Rectangle<int> arrowArea (int track) const;
    static constexpr int arrowRowHeight = 14;
    // round 190tm (issue #361, FL 2026 live check 12-01): FL's icon row at the strip's foot, above the route arrow, one
    // icon a row: "Enable effect slots / view editors", "Track latency", "Arm disk recording"
    static constexpr int iconPitch = 18;
    static constexpr int iconRows = 3;
    juce::Rectangle<int> effectSlotsIcon (int track) const;
    juce::Rectangle<int> latencyIcon (int track) const;
    // issue #154 part 2 (round 190io): the strip's insert effects list (empty while the view is off)
    juce::Rectangle<int> insertsArea (int track) const;
    int insertsFirst (int track) const;
    int insertsItemAt (int track, juce::Point<int> p) const;
    juce::String loadingInsertAt (int track, juce::Point<int> p) const;
    void paintStripInserts (juce::Graphics& g, int track);
    void paintFlInsertList (juce::Graphics& g, int track); // FL's Extra large list (round 190jd)
    bool insertsMouseDown (const juce::MouseEvent& e, int track);
    bool insertsMouseDrag (const juce::MouseEvent& e);
    bool insertsMouseUp (const juce::MouseEvent& e);
    bool insertsWheel (const juce::MouseEvent& e, float deltaY);
    EffectsPanel& insertActions (int insert);
    std::unique_ptr<EffectsPanel> insertActionsPanel; // never shown: the Mixer slot's own code for the list's edits
    std::map<int, int> insertsScroll;                        // insert -> first row shown
    int insertsPressTrack = -1, insertsPressItem = -1, insertsDropTrack = -1, insertsDropAt = -1, hoverInsertItem = -1;
    bool insertsDragging = false, hoverInsertLed = false;
    juce::Rectangle<int> armArea (int track) const;
    juce::Rectangle<int> inputArea (int track) const; // the input level bar (inserts with an input source)
    juce::Rectangle<int> stereoArea (int track) const;
    // round 190lr (DF-80, FL's mixer track: polarity and swap icons left of the stereo separation knob, light blue when on)
    juce::Rectangle<int> invertIcon (int track) const;
    juce::Rectangle<int> swapIcon (int track) const;
    juce::Rectangle<int> meterArea (int track) const;
    // round 177d: the gain-reduction meter beside the peak meters (only on strips with one of LYNX's own dynamics)
    juce::Rectangle<int> grArea (int track) const;
    float gainReduction (int track) const; // 0..1 over mixerops::gainReductionRangeDb, -1: no such effect on the strip
    juce::Rectangle<int> sendArea (int track) const;   // send level knob (routing lane)
    juce::Rectangle<int> headerArea (int track) const;
    juce::Rectangle<int> faderRail (int track) const;  // the fader without the meters
    int laneTop() const noexcept;
    void paintRouting (juce::Graphics& g);
    void showTip (Part part, int track, bool transient);
    // a press on a fader's rail (FL: steps towards the mouse while held, REA_rodada177a section 4.2): the insert or VCA strip
    // held (railNone: nothing), and where the mouse is; the repeat runs only while the button is down
    static constexpr int railNone = -1000000;
    int railStrip = railNone;
    int railMouseY = 0;
    double railPressMs = 0.0; // when the rail press began (the steps are counted from it)
    int railSteps = 0;
    juce::TimedCallback railRepeat { [this] { stepHeldRail(); } };
    void pressRail (int strip, int mouseY);
    float railTarget (int strip) const;
    void stepRailOnce();
    juce::Rectangle<int> tipArea (Part part, int track) const;
    void setHover (Part part, int track);
    Part hoverPart = Part::none;
    int hoverTrack = -1;
    int headerDragTrack = -1;   // dragging a header sideways reorders the inserts
    // Ctrl(+Shift)+click / drag across the strips (FL): the range from the anchor to the mouse is selected (or removed)
    int selectAnchor = -1;
    bool selectAdding = true;
    std::vector<int> selectBase; // the selection kept under the range (Ctrl+Shift)
    bool ctrlClickPending = false; // Ctrl alone: a release on the same strip toggles it (LYNX extra, issue #163)
    void dragSelectTo (int track);
    bool headerDragged = false;
    void showSendMenu (int track);
    void addPreFaderItem (juce::PopupMenu& menu, int from, int track); // LYNX's pre-fader switch of a send (round 190aq)
    void routeSelection (int track, mixerops::RouteKind kind); // the selected inserts into `track` (FL's route arrow)
    void soloExclusive (int track);
    std::vector<int> selection { 0 };
    bool followPending = false; // a followPlaylistGroups edit is on its way (round 186c)
    std::vector<std::pair<int, float>> groupStart; // (track, value) of the selection when a group drag starts
    float groupGrab = 0.0f;
    void showMenu (int track);
public:
    bool openMenuForSelected(); // round 190yv (a11yKeyboard 4d044a): the selected track's menu at its strip (Shift+F10 / Menu key)
    juce::PopupMenu menuForPalette (juce::String& title); // round 190zg-b (8571de): that menu, not shown (the command palette)
    // round 190zg-b (C-mixer f869ab; ui/MixerAccessibility190zg.inc): the selected strip's focus ring, shown once the keys
    // moved the selection (a click hides it) while the Mixer has the keys (keysHere: MainComponent's focus, unset = yes)
    bool keyRing = false;
    static inline std::function<bool()> keysHere;
    void showKeyRing() { keyRing = true; repaint(); }
    bool keyRingShownForCheck() const noexcept { return keyRing; }
    int a11yStripCountForCheck() const noexcept { return (int) a11yStrips.size(); }
private:
    void askInsertCount(); // the "+" menu's "Increase number of tracks to..." (round 190fl)
    // the track menu's "Insert multiple..." (before track `at`) / the "+" menu's "Add multiple..." (`adding`: at the end);
    // FL 2026's boxes, defaults and range rules (round 190gw)
    void askInsertMultiple (int at, bool adding = false);
public:
    static std::unique_ptr<juce::AlertWindow> makeInsertMultipleBox (bool adding); // (its box; --hdrshot190ft draws it)
private:
    void showTrackEq (int track);
    ui::ValueSpec specFor (Part part, int track) const;
    void setValue (Part part, int track, double value);
    double valueOf (Part part, int track) const;
    // round 190zg-b (K-a11yScreenReader d5a8e4; ui/MixerAccessibility190zg.inc): the strips' stand-ins for a screen reader,
    // made only once one asks for the strips; and the keyboard's focus ring (C-mixer f869ab)
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    bool a11yOn = false;
    std::vector<std::unique_ptr<a11y::Proxy>> a11yStrips;
    void syncA11yStrips();
    void paintKeyRing (juce::Graphics& g);

    AudioEngine& engine;
    int selected = 0;
    int visibleHeight = 400;

    Part dragPart = Part::none;
    int dragTrack = -1;
    float dragStartValue = 0.0f;
    ui::ValueDrag drag;

    std::vector<meters::PeakHold> levels; // per track*2: bar, peak hold and clip latch
    // round 190qh: the peak values (linear, the highest since a reset) and the correlation bars (smoothed), per track,
    // and what each shows now (tenths of a dB, pixels: a change repaints only its box)
    std::vector<float> peakHeld, correlation;
    std::vector<int> peakShown, correlationShown;
    std::map<int, InputMonitor> monitorBefore; // (round 190qh) the mode each insert had before "Input monitoring on"
    juce::Rectangle<int> peakValueArea (int track) const;
    juce::Rectangle<int> correlationArea (int track) const;
    // (round 190rd: drawn into the cached picture as well; nothing of them is drawn over it each frame)
    void paintPeakValue (juce::Graphics& g, int track) const;
    void paintCorrelation (juce::Graphics& g, int track) const;
    bool advanceExtras (float elapsedMs, bool showing);
    float extrasSinceMs = 1.0e9f; // (round 190rd: time since the extras' last turn; the first frame is one)
    std::vector<float> inputLevels;       // per track: input level (decaying)
    // round 190lr (DF-60): the waveform view's history, one row per 1/70 s: waveRing[row * meters + meter] (meter = track
    // * 2 + side), the newest row at waveHead; each meter's rows since its last sound (no repaint once all have scrolled out)
    std::vector<float> waveRing, waveFrameMax;
    std::vector<int> waveQuiet;
    int waveHead = 0;
    double waveAccumMs = 0.0;
    static constexpr int waveRows = 512;
    void advanceWaves (double elapsedMs, juce::Rectangle<int>& dirty, bool showing);
    void paintMeterWave (juce::Graphics& g, int t, juce::Rectangle<int> area) const;
    std::vector<int> grShown;             // per track: the gain-reduction meter's drawn height (-1: none)
    ui::FrameTicker frames { *this, [this] (double ms) { return liveFrame (ms); } };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MixerStrips)
};

// Effects panel for the selected track, in FL's layout (REA round 104): the audio input row, the effect slots (FL's 10;
// up to 25 as FL 2026.2, round 190qf), the knobs of the chosen slot (LYNX), then the insert's built-in 3-band EQ and its
// audio output target.
//  - click an empty slot ("Slot N"): choose an effect; click an occupied one: edit its knobs; double click: its window
//  - the arrow on the left of a slot (or right-click): the slot's options (add / replace, move, delete...)
//  - on the right of a slot: the mix knob (drag; double-click resets to 100%) and the LED (on/off, bypass)
//  - EQ: drag a band's handle in the graph (frequency and gain; wheel: width), its fader (gain) or its knobs
//    (frequency, width)
class EffectsPanel final : public juce::Component,
                           public ui::HintSource,
                           public ui::QuickTipSource,
                           public demo::CellSource,
                           public juce::DragAndDropTarget,
                           public juce::FileDragAndDropTarget,
                           public slotdrag::Target,
                           private juce::ChangeListener,
                           private juce::Timer
{
public:
    // Issue #370 (round 190ua, FL 2026 live 12-02): an effect dragged here from a slot menu's "Save preset as..." (or the
    // LYNX extra's slot name): on an empty slot it lands there, on a filled one it replaces it ("replace effect plugin"),
    // anywhere else in the panel it takes the first free slot; the copy is selected and its window opens.
    std::pair<int, int> slotDropAt (juce::Point<int> local) const override;
    void slotDropped (const slotdrag::Payload& payload, juce::Point<int> local) override;
    // Effect presets (.fst) dragged from the Browser or Explorer, and effects dragged from the Browser's Plugin
    // database (round 162): dropped on a slot they replace it, anywhere else they go into the first free slot.
    bool isInterestedInDragSource (const SourceDetails& details) override;
    void itemDropped (const SourceDetails& details) override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    bool dropPreset (const juce::File& file, juce::Point<int> position);
    bool dropEffect (EffectSlot fx, juce::Point<int> position);
    // Round 190zp-c (K-feedback 0ec299): while an effect, a preset or a preset file is dragged over the panel, the slot it
    // would land on is outlined with what the drop does there ("Replace" on a filled slot, "Add here" on an empty one, the
    // list outlined with "First free slot" elsewhere), as the strips mark theirs (round 190wt)
    void itemDragEnter (const SourceDetails& details) override { itemDragMove (details); }
    void itemDragMove (const SourceDetails& details) override;
    void itemDragExit (const SourceDetails&) override { markDrop (std::nullopt); }
    void fileDragEnter (const juce::StringArray& files, int x, int y) override { fileDragMove (files, x, y); }
    void fileDragMove (const juce::StringArray& files, int x, int y) override;
    void fileDragExit (const juce::StringArray&) override { markDrop (std::nullopt); }
    void paintOverChildren (juce::Graphics& g) override;
    void markDrop (std::optional<juce::Point<int>> at);
    int dropMarkForCheck() const noexcept { return dropMark; } // -2 none, -1 the first free slot, else the row
    juce::String dropMarkTextForCheck() const;
    // A generator dragged from the Plugin database onto the panel (a slot or anywhere else): as on the strip, a new
    // channel routed to the panel's insert; the slots don't change (FL 2026, round 167u).
    std::function<void (int, ChannelDef)> onInstrumentDropped;

    explicit EffectsPanel (AudioEngine& engine);
    ~EffectsPanel() override;

    void setTrack (int track);
    int getSelectedSlot() const noexcept { return selectedSlot; }
    // round 190zp-c (K-a11yScreenReader d5a8e4; ui/MixerSlotsAccessibility190zp.inc): the effect slots' stand-ins for a
    // screen reader, made only once one asks for the panel
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    void syncA11ySlots();
    bool a11yOn = false;
    std::vector<std::unique_ptr<a11y::Proxy>> a11ySlots;
    juce::Rectangle<int> slotBoundsForCheck (int row) const { return slotBounds (row); } // --selftest (ui/MixerBasicsCheck.h)
    juce::Rectangle<int> ledBoundsForCheck (int row) const { return ledBounds (row); } // (round 190qh's shot route)
    // --slots260shot / --selftest slots260 (round 190qf): the slot list's first row in view, the "+" tab and the scroll bar
    int firstRowForCheck() const { return firstRow(); }
    juce::Rectangle<int> addTabForCheck() const { return addTabBounds(); }
    juce::Rectangle<int> slotScrollForCheck() const { return slotScrollBounds(); }
    juce::Rectangle<int> fxSwitchForCheck() const; // (round 190to: the FX button, FL's per-insert effects switch)
    // round 190pl (--demo, ID mixer.slots): column = an insert slot's row (row ignored)
    juce::Rectangle<int> demoCellBounds (int, int column) const override { return column >= 0 && column < maxEffectSlots ? slotBounds (column) : juce::Rectangle<int>(); }
    // round 190oa (DF-86, --details190oashot): FL's EQ gestures on band `band`'s handle — a right-drag of `dy` px up,
    // or `notches` wheel notches; true while the right-drag paints the curve orange (between press and release)
    bool eqGestureForSnapshot (int band, int dy, int notches);
    void deleteSlot (int slot); // removes the slot's effect (its menu's Delete, the Delete key)
    void savePluginPresetAs (int slot); // a hosted plugin's "Save preset as..." from the slot menu (round 190rz)
    void saveNativePresetAs (int slot); // a built-in effect's "Save preset as..." from the slot menu (round 190ua)
    void askDeleteSlot (int slot); // the slot menu's Delete... (and Del in it): FL's confirm first (round 190rx)
    void groupIntoRack (int slot, bool all); // round 183c: Live's Group, the slot (or the chain) into an Audio Effect Rack
    void selectSlot (int slot)
    {
        selectedSlot = slot;
        repaint();
    }
    void openSlotEditor (int slot) { openEditor (slot); }

    // Round 183a: the Detail View's device cards use the slots' own menus and windows through these, so the Mixer and
    // the Device View stay one code path. The menus open over `target` (nullptr: this panel, the Mixer's own case).
    void setMenuTarget (juce::Component* target) noexcept { menuTarget = target; }
    void showSlotMenuFor (int slot)
    {
        selectedSlot = slot;
        showSlotMenu (slot);
    }
    void showAddMenuFor (int row) { showAddMenu (row); }
    // Issue #206 (round 190lw, a LYNX extra): a double-click on an empty slot opens the effect search (the Quick-add
    // palette with the effects alone, its search box focused); the chosen effect lands in that slot. FL's single click
    // (the plugin menu at once) stays: the menu is closed when the second click comes.
    // Issue #572 (round 193b2, a LYNX extra): `replace` for a filled slot (Ctrl+middle-click): the pick takes its effect's place
    void showSlotSearch (int row, bool replace = false);
    void replaceSlot (int slot, EffectSlot fx); // the slot's menu › Replace, and a pick of the search on a filled slot (issue #572)
    // FL 2026's middle-click on a filled slot (round 190tc): its in-place "Plugin name" box over the slot
    void renameSlotInPlace (int slot);
    // issue #206 follow-up (round 190qb): the Playlist header's "+ Add" (its insert effects column) opens this insert's
    // add menu on a click; a second press on that menu soon after is a double-click: the effect search for `row`
    void armSlotSearchOnSecondClick (const juce::MouseEvent& e, int row) { armSecondClick (e, row); }
    std::unique_ptr<juce::Component> makeSlotSearch (int row, bool replace = false); // (the shot route shows it in a window of its own)
    std::function<void (juce::PopupMenu&, int slot)> extendSlotMenu; // items put first in a slot's menu (nullptr: none)
    // round 190qh (D2-MX12): the Mixer's selected inserts (a slot LED then acts on all of them); nullptr: this insert only
    std::function<std::vector<int>()> selectedInserts;
    static inline juce::PopupMenu* slotMenuForSnapshot = nullptr;    // the shot routes: the next slot menu goes here instead of opening
    static inline juce::PopupMenu* addMenuForSnapshot = nullptr;     // (round 191u) the same for an empty slot's add menu
    // Round 191u (round 2, item a1): `fx` into the insert's first empty slot, its window opened as a menu pick opens it;
    // the slot's index, -1 when the insert is full
    int addEffectToFreeSlot (EffectSlot fx);
    static constexpr int cancelledAdd = -2; // (round 192a: the user did not want to wait for the plugin's turn: nothing was added)
    // Round 190ce: the slot menu's "Hot-swap in the Browser" (set once by the main window; nullptr: no such item)
    static inline std::function<void (int track, int slot)> onHotSwapSlot;
    // the knob of parameter `param` of effect `slot` (param -1: the slot's Mix), as the Mixer shows and sets it
    ui::ValueSpec slotParamSpec (int param, int slot) const { return specFor (param < 0 ? mixParam : param, slot); }
    double slotParamValue (int param, int slot) const { return valueOf (param < 0 ? mixParam : param, slot); }
    void setSlotParam (int param, int slot, double value) { setValue (param < 0 ? mixParam : param, slot, value); }
    void toggleSlotEditor (int slot) { toggleEditor (slot); }

    // Sizes the panel for a view of `viewWidth` x `viewHeight` (round 163): when the slots and the EQ don't both fit,
    // the EQ folds to its title bar (click it to unfold); when even that doesn't fit, the panel is taller than the
    // view and the viewport around it scrolls. Nothing overlaps at any height or UI zoom.
    void fitToView (int viewWidth, int viewHeight, int scrollBarThickness);
    bool isEqFolded() const noexcept { return eqFolded; }
    // the heights the panel needs with the EQ open and folded (the knobs of the selected effect may be cut below)
    int neededHeight (bool folded) const;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    ui::Hint hintAt (juce::Point<int> position) override;
    juce::String quickTipAt (juce::Point<int> p, juce::Rectangle<int>& target) const override; // (round 192a2: a slot that loads)

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    // round 190zk (E-smartDisable a24bfd, LYNX extra "mixer.sleepingSlots"): bit i = the shown insert's slot i sleeps now
    std::uint32_t sleepingSlots() const;
    std::uint32_t asleepShown = 0;
    void showTip (int param, int slot, bool transient);
    // the input row above the slots (inserts only): arm switch, input source box with its level
    juce::Rectangle<int> armBounds() const;
    juce::Rectangle<int> inputBoxBounds() const;
    int hoverInput = 0; // 1 = arm, 2 = input box
    std::array<float, 2> inputLevel {};
    int hoverSlot = -1, hoverParam = -1;  // hover feedback: the slot row, the knob (mixParam = a slot's dry/wet)
    bool hoverLed = false;
    ui::ValueSpec specFor (int param, int slot) const; // param = mixParam: the slot's dry/wet
    double valueOf (int param, int slot) const;
    void setValue (int param, int slot, double value);
    int mixKnobAt (juce::Point<int> p) const; // slot whose dry/wet knob is at p, or -1
    juce::Rectangle<int> slotBounds (int slot) const;
    juce::Rectangle<int> mixBounds (int slot) const; // dry/wet knob on the slot's row
    static constexpr int mixParam = -2;
    // FL's layout (REA round 104)
    juce::Rectangle<int> arrowBounds (int slot) const; // the slot's options arrow
    juce::Rectangle<int> ledBounds (int slot) const;   // the slot's on/off LED
    int bottomTop() const;                             // top of the EQ + output section
    bool eqShown() const;                              // false in a clean mixer (round 163)
    int belowHeight (bool folded) const;               // height of the EQ + output section
    juce::Rectangle<int> eqFoldBounds() const;         // the EQ's title bar (click: fold / unfold)
    void refit();
    bool eqFolded = false;
    int viewWidth = 0, viewHeight = 0, scrollBarThickness = 0;
    static inline int eqFoldChoice = 0;                // 0 automatic, 1 open (the user unfolded it), 2 folded by the user
    juce::Rectangle<int> eqGraphBounds() const;
    juce::Rectangle<int> eqFaderBounds (int band) const;
    juce::Rectangle<int> eqKnobBounds (int band, int what) const; // what: 1 = frequency, 2 = width
    juce::Rectangle<int> outputBounds() const;
    juce::Point<float> eqHandle (int band) const;      // where a band's handle sits in the graph
    int eqControlAt (juce::Point<int> p) const;        // an EQ control under p (eqParamBase/eqPointBase codes), or 0
    void paintEq (juce::Graphics& g);
    void setEqFromGraph (int band, juce::Point<int> p);
    void showOutputMenu();
    juce::String outputName() const;
    static constexpr int eqParamBase = -100; // eqParamBase - band * 3 - what (0 gain, 1 frequency, 2 width), stored 0..1
    static constexpr int eqPointBase = -200; // eqPointBase - band: dragging the band's handle in the graph
    static bool isEqParam (int p) noexcept { return p <= eqParamBase && p > eqParamBase - 9; }
    static bool isEqPoint (int p) noexcept { return p <= eqPointBase && p > eqPointBase - 3; }
    int hoverEq = 0;
    bool hoverOutput = false, hoverArrow = false;
    static constexpr int gateStepParam = -3; // drawing the volume gate steps
    juce::Rectangle<int> knobBounds (int param) const;
    juce::Rectangle<int> knobBoundsIn (int param, int areaBottom) const; // laid out above areaBottom
    int selectedEffectBottom() const; // the lowest edge of the selected effect's controls (laid out from the top)
    int fittedSlot = -2, fittedKind = -2; // the selected effect the panel's height was fitted to
    bool gateSelected() const;
    juce::Rectangle<int> gateStepsBounds() const;
    void setGateStep (juce::Point<int> p);
    void showGatePatterns();
    static constexpr int bandLevelParam = -4; // drawing the Fruity Vocoder's band levels
    bool vocoderSelected() const;
    juce::Rectangle<int> bandLevelsBounds() const;
    void setBandLevel (juce::Point<int> p);
    void showBandLevelMenu();
    bool tuneSelected() const;                // LYNX Tune: its 12 note switches are a keyboard strip
    juce::Rectangle<int> tuneKeysBounds() const;
    void toggleTuneNote (juce::Point<int> p);
    int knobAt (juce::Point<int> p) const;
    const std::vector<EffectSlot>* slots() const;
    void showAddMenu (int slot);
    void showSlotMenu (int slot);
    int placeEffectAtRow (int row, EffectSlot fx); // the effect into empty slot `row` (FL's slot places); its index, -1 none
    // issue #206: the press that opened an empty slot's menu, and the watch for the second press (it lands on the menu's
    // window, so the panel never sees it as a double-click; core/SecondClick.h)
    struct SecondClickWatch;
    std::unique_ptr<SecondClickWatch> secondClick;
    void armSecondClick (const juce::MouseEvent& e, int row);
    void disarmSecondClick();
    juce::Rectangle<int> pluginButtonBounds() const;
    // FL 2026.2's effect slots (PR #260, round 190qf): the list keeps the height of FL's 10 rows and scrolls when the
    // insert has more (up to 25); the "+" tab under it adds one row. slotBounds() is empty for a row scrolled out of view.
    int rowCount() const;                          // the insert's slot rows (mixerops::effectRowCount)
    int firstRow() const;                          // the first row in view
    bool slotsScroll() const { return rowCount() > flEffectSlots; }
    juce::Rectangle<int> listBounds() const;       // the slot list (10 rows high)
    juce::Rectangle<int> slotScrollBounds() const; // its scroll bar (empty when it does not scroll)
    juce::Rectangle<int> addTabBounds() const;     // FL 2026.2's "+" tab under the list
    int slotsBottom() const;                       // below the list and the tab
    void scrollSlotsTo (int first);
    void revealRow (int row);
    void addSlotRow();
    void showAddTabMenu();
    void openEditor (int slot);
    // Freeze (round 190ff): a track freeze holds this insert's effects (not loaded): a click, wheel or drop on the slots
    // (the FX switch, the side-chain button) is refused with a notice; the EQ, fader and routing stay live. True = refused.
    bool refuseFrozenSlots (juce::Point<int> p);
    void toggleEditor (int slot); // FL: a click on the slot's name shows or hides its window (round 170b)
    juce::Rectangle<int> editorButtonBounds() const;
    // Round 177b: the selected effect's "Sidechain from" picker (effects with a side input; empty bounds = none)
    juce::Rectangle<int> sidechainButtonBounds() const;
    int titleRowY() const;
    void paintSidechainButton (juce::Graphics& g, const EffectSlot& slot);
    bool hoverSidechain = false;
    void openPluginWindow (int slot);
    juce::Rectangle<int> fxSwitchBounds() const; // all effects on/off; right-click opens/closes their windows
public:
    void toggleAllWindows(); // (round 190tm: also the strip's "Enable effect slots / view editors" icon, right-click)
private:
    int slotAt (juce::Point<int> p) const;
    juce::String loadingNameAt (juce::Point<int> p) const; // (round 192a2)
    int dragSlot = -1, dropSlot = -1; // dragging a slot (an effect index) to another slot (a row)
    // the rows of FL's slot places (round 170b): the row an effect shows in, the effect in a row (-1 = empty)
    int rowOf (int index) const;
    int effectIn (int row) const;
    double wheelAccumulator = 0.0; // a trackpad's small wheel steps over a slot, added up
    int wheelSlot = -1;
    int slotScroll = 0;            // the slot list's first row in view (round 190qf; firstRow() keeps it in range)
    int dropMark = -2;             // round 190zp-c: the row a drag over the panel would land on (-1 the first free slot, -2 none)
    double slotScrollWheel = 0.0;  // a trackpad's small steps scrolling the list, added up
    bool slotScrollDrag = false;   // dragging the list's scroll bar
    bool hoverAddTab = false;
    juce::uint32 wheelTime = 0;
    // A/B compare: a spare state per (insert, slot), swapped with the live one on request (not saved); shared by every
    // panel (round 183a: the Device View's cards reach the same B as the Mixer)
    static inline std::map<std::pair<int, int>, EffectSlot> spare;
    juce::Component* menuTarget = nullptr; // (round 183a) where the slot menus open; nullptr = this panel
    juce::Component* menuOwner() noexcept { return menuTarget != nullptr ? menuTarget : this; }
    std::unique_ptr<juce::FileChooser> sampleChooser; // Newtone / Newtime source sample

    AudioEngine& engine;
    int track = 0;
    int selectedSlot = -1;
    int dragParam = -1;
    bool eqLevelDrag = false;                    // (round 190oa, DF-86: FL's right-drag on an EQ band = its level)
    std::pair<float, float> eqLevelFrom { 0.0f, 0.0f }; // (the press: mouse y, the band's level in dB)
    float dragStart = 0.0f;
    ui::ValueDrag drag;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectsPanel)
    std::unique_ptr<ui::TimerWhileShowing> showingTimer; // the polling timer, only while on screen (round 174f)
};

// FL's "Mixer layout" drop-down in the Mixer's title bar (issue #52, REA round 168h): the current layout's name and a
// chevron; a click lists Compact, Compact 2, Compact alt | Wide, Wide 2, Wide 3, Wide alt | Extra large.
class MixerLayoutBox final : public juce::Component,
                             public juce::SettableTooltipClient
{
public:
    explicit MixerLayoutBox (MixerStrips& strips);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    static juce::PopupMenu menu (MixerStrips& strips); // also in the mixer menu's View section
    static constexpr int width = 112;

private:
    MixerStrips& strips;
};

// Round 190qh (D2-MX1, a LYNX extra after Studio One): the S and M chips right of the layout box in the Mixer's title bar.
// "S" lights while an insert is soloed, "M" while one is muted (a locked mute aside); a click clears them all and
// remembers them (Un-solo / Un-mute all), and the chip, outlined then, brings them back. Nothing shows while there is
// nothing to clear or restore.
class MixerSwitchChips final : public juce::Component,
                               public juce::TooltipClient
{
public:
    MixerSwitchChips (AudioEngine& engine, MixerStrips& strips);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    juce::String getTooltip() override;
    static constexpr int width = 46;
    enum class Look { hidden, lit, restore };
    Look lookOf (bool solo) const; // (also for the shot route)
    juce::Rectangle<int> chipBounds (bool solo) const;

private:
    AudioEngine& engine;
    MixerStrips& strips;
};

// The Mixer's title bar tools (round 190qh): FL's layout box where it always was, then the S / M chips (nothing drawn
// while hidden: the title bar looks as before)
class MixerTitleTools final : public juce::Component
{
public:
    MixerTitleTools (MixerSwitchChips& c, MixerLayoutBox& l) : chips (c), layout (l)
    {
        addAndMakeVisible (addAfter);
        addAndMakeVisible (chips);
        addAndMakeVisible (layout);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        addAfter.setBounds (r.removeFromLeft (addWidth).reduced (1, 3)); // (round 190vt: FL's "+" right before its layout name)
        layout.setBounds (r.removeFromLeft (MixerLayoutBox::width));
        chips.setBounds (r);
    }
    static constexpr int addWidth = 26;
    static constexpr int width = addWidth + MixerSwitchChips::width + MixerLayoutBox::width;
    // Round 190vt (QW-F12): FL's "Add a new track after the selected track" (wired by MixerComponent)
    IconButton addAfter { "mixerAddAfter", Icon::plus };

private:
    MixerSwitchChips& chips;
    MixerLayoutBox& layout;
};

class MixerComponent final : public juce::Component,
                             public ui::ContextMenuTarget // (round 190yv, a11yKeyboard 4d044a)
{
public:
    explicit MixerComponent (AudioEngine& engine);
    bool openContextMenuFromKeyboard() override { return strips.openMenuForSelected(); } // round 190yv (4d044a)
    juce::PopupMenu contextMenuForPalette (juce::String& title) override { return strips.menuForPalette (title); } // round 190zg-b (8571de)
    // round 190zp-c (8571de, extended): the selected slot's menu (the one a click on the slot opens)
    void moreContextMenusForPalette (std::vector<std::pair<juce::String, juce::PopupMenu>>& menus) override;
    void resized() override;

    // Selects the first track that has effects (used by --snapshot mode).
    void selectFirstTrackWithEffects();
    void selectTrack (int track); // also scrolls the strip into view
    // round 190ta: FL's Channel rack "Select mixer tracks for the selected channels": these tracks selected, `primary` shown
    void selectTracks (std::vector<int> tracks, int primary) { selectTrack (primary); strips.setSelection (std::move (tracks), primary); }
    void selectSlot (int slot) { effects.selectSlot (slot); }
    // (round 190mp, DF-77: the shots read the selected track's slot menu as built)
    juce::PopupMenu slotMenuForSnapshot (int slot)
    {
        juce::PopupMenu menu;
        EffectsPanel::slotMenuForSnapshot = &menu;
        effects.showSlotMenuFor (slot);
        EffectsPanel::slotMenuForSnapshot = nullptr;
        return menu;
    }
    int getSelectedTrack() const noexcept { return strips.getSelectedTrack(); }
    EffectsPanel& getEffectsForSnapshot() noexcept { return effects; } // (round 190oa)
    // round 191u (a1): the command palette's effect rows: into the selected insert's first empty slot (-1: none)
    int addEffectToSelectedTrack (EffectSlot fx) { return effects.addEffectToFreeSlot (std::move (fx)); }
    // Round 183a: the strips' meters run (they are on screen), and the level one shows.
    bool metersShowing() const { return strips.isShowing(); }
    float shownLevel (int track, int side) const noexcept { return strips.shownLevel (track, side); }
    // Selects the insert and slot and opens the effect's editor (the Browser's "Current project > Effects")
    void openSlotEditor (int track, int slot)
    {
        selectTrack (track);
        effects.selectSlot (slot);
        effects.openSlotEditor (slot);
    }

    // The key map's mixer.* actions.
    bool runAction (const std::string& id);

    // Adds an effect to the first free slot of the selected insert (quick-add palette). False when full.
    // `cancelled` (round 192a): the user did not want to wait for the plugin's turn in its group's process: nothing was added
    bool addEffectToSelected (EffectSlot slot, bool* cancelled = nullptr);
    // A mixer preset opened from the Browser (FL: onto the selected tracks)
    bool loadPresetOnSelection (const juce::File& file);
    // A generator dragged from the Browser onto a strip (the owner has the Channel Rack that adds the channel).
    std::function<void (int, ChannelDef)> onInstrumentDropped;
    MixerStrips& getStripsForSnapshot() { return strips; }
    MixerLayoutBox& getLayoutBox() { return layoutBox; } // the main window puts it in the Mixer's title bar
    MixerTitleTools& getTitleTools() { return titleTools; } // (round 190qh: the S / M chips and the layout box)
    MixerSwitchChips& getSwitchChips() { return switchChips; }

    static constexpr int effectsWidth = 300;
    // round 190zp-c (C-mixer fdec81; FL 2026 Mixer › View › "Track inspector on left side", capture mv-toggled-inspectorleft.png):
    // the effects panel on the strips' left instead of their right (off by default, as FL; ui-options.txt mixerInspectorLeft)
    static inline bool inspectorLeft = false;

    // Round 190zp-c (C-mixer f869ab): the Mixer's view of a project (the selected inserts and the one shown first, the
    // horizontal scroll) kept per user in project-views.json ("mixer"), never in the .lynx; the strip width stays the
    // user's own Mixer layout (FL keeps FXViewMode per user, REA 168h)
    juce::var viewState() const;
    bool restoreViewState (const juce::var& state);
    void rememberViewState (const juce::File& project);
    void restoreViewState (const juce::File& project);
    juce::Point<int> scrollForCheck() const { return viewport.getViewPosition(); }
    void scrollForCheck (juce::Point<int> p) { viewport.setViewPosition (p); }

private:
    AudioEngine& engine;
    MixerStrips strips;
    juce::Viewport viewport;
    juce::Viewport effectsView; // the effects panel scrolls when the mixer is short (round 163)
    EffectsPanel effects;
    MixerLayoutBox layoutBox { strips };
    MixerSwitchChips switchChips { engine, strips };
    MixerTitleTools titleTools { switchChips, layoutBox };
};
} // namespace lynx
