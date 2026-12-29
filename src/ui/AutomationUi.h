#pragma once

#include "engine/AudioEngine.h"

namespace lynx
{
// Readable name of what an automation controls ("Kick - Volume", "Insert 3 - Pan"...).
juce::String describeAutomationTarget (AudioEngine& engine, const AutomationTarget& target);

// The target's current value as its control shows it ("78%", "-3.2 dB", "L50", a plugin parameter's own text);
// "" when the target is gone (round 162d: the toolbar's last-tweaked read-out).
juce::String describeTargetValue (AudioEngine& engine, const AutomationTarget& target);

// Creates an automation for the target, starting at the current value, plus a clip of it in the Playlist
// (from the start of the song to its end, on a free track), like FL's "Create automation clip".
void createAutomationClip (AudioEngine& engine, const AutomationTarget& target);
// A plugin menu's "Automation for last tweaked parameter (<its name>)": creates the automation clip of the last tweaked
// parameter (AudioEngine::getLastTweaked) when it is one of the plugin `owner` names: a channel (any channel target) or a
// mixer effect slot (an effectParam target). No action when the last control moved is another one: the item is greyed.
struct LastTweakedItem
{
    juce::String text;
    std::function<void()> action;
};
LastTweakedItem automateLastTweakedItem (AudioEngine& engine, const AutomationTarget& owner);
// Round 177b: a lane for the target under a Playlist track (`track` < 0: autolanes::trackFor), a flat line at the
// current value; the existing lane when the track has one for it.
void createAutomationLane (AudioEngine& engine, const AutomationTarget& target, int track = -1);
// The same with a given name and value (a flat line), for any target (none: an unlinked clip).
void addAutomationClip (AudioEngine& engine, const AutomationTarget& target, const std::string& name, float value);
// Issue #315 (round 190y1, a LYNX extra; core/PreFxVolume.h): "Create pre-FX volume automation" on mixer track `track`:
// Fruity Balance in slot 1 (the one already there is used; a taken slot 1 moves the effects down one slot), then FL's
// "Create automation clip" on its Volume, named "<track> - Pre-FX volume", as one undo step; opens the clip. Returns the
// automation's index, -1 when the insert has no free slot (a hint says so).
int createPreFxVolumeAutomation (AudioEngine& engine, int track);
// The item's caption for a control's menu (mixer track volume; a channel's volume on an insert names that insert), and
// the mixer track it acts on; "" / -1 for other controls.
juce::String preFxVolumeItemText (const AudioEngine& engine, const AutomationTarget& target);
int preFxVolumeTrackOf (const AudioEngine& engine, const AutomationTarget& target);
// FL's "Automation Clip" generator (Plugin picker, round 175b): an automation linked to nothing, its clip on a free
// Playlist track, its editor open.
void createUnlinkedAutomationClip (AudioEngine& engine);

// Round 165: shared by the point editor and the Playlist's in-clip editing — a point's value as text (percent, or BPM
// for the tempo), the copied value of FL's "Copy value" (< 0 = none) and FL's "Type in value..." dialog.
juce::String automationPointValueText (const AutomationTarget& target, float value);
// Round 190yl: the same in the target's own unit where its control has one (targetValueTextAt), else the above.
juce::String automationPointValueText (AudioEngine& engine, const AutomationTarget& target, float value);
// Round 190em: a target's value `value` (0..1) in the unit its control shows (dB, pan, BPM, a LYNX effect's own unit, a
// hosted plugin's own text); "" when there is none.
juce::String targetValueTextAt (AudioEngine& engine, const AutomationTarget& target, float value);
float& copiedAutomationValue();
// `lfoAmplitude` (round 190rx): the point is one of the LFO's amplitude points (the editor's LFO mode edits those, so its
// point numbers count them), not one of the clip's own points.
void typeAutomationPointValue (AudioEngine& engine, int automation, int point, bool lfoAmplitude = false);


// Round 190bw, FL's per-point curve modes. FL's envelope editor remembers the mode and the tension last used and gives
// them to the next new point [DECOMP FLEngine 0xcce3b0: new point; 0xcd79f0: "change point curve"; 0xcc9790: tension
// drag; 0xccfd0c: "default tension"]. One memory for the point editor and the Playlist's in-clip editing (LYNX's
// tension sign).
struct AutomationPointMemory
{
    int mode = 0;
    float tension = 0.0f;
};
AutomationPointMemory& automationPointMemory();
// The menu of point `point` of an automation (round 192c: the Playlist's clip and the Piano roll's lane show the same one).
juce::PopupMenu automationPointMenu (AudioEngine& engine, int automation, int point);
// The header of FL's automation point menu: the point's number and the clip's point count, "Point 2/14" (`point` is
// 0-based) [live FL check 190cq, shot curves190bw-01].
juce::String automationPointMenuHeader (int point, int count);
// The "Mode" block of FL's automation point menu (EEACPointMenu): the header and the 13 modes as radio items in FL's
// order (Smooth, Hold, Single curve, Single curve 2, Single curve 3, Double curve…, Wave). `current`: the mode of the
// segment that ends at the point (−1: none ticked); `enabled` false on the first point, which ends no segment.
void addAutomationModeItems (juce::PopupMenu& menu, int current, bool enabled, std::function<void (int)> pick);

// The next sample (x1, y1) of an automation curve drawn from (x0, y0), keeping the jumps of Hold, Stairs and Pulse
// segments square: when the curve's level halfway between the two samples (`midY`, asked only for a big change)
// equals one of them, the line turns a corner instead of slanting.
template <typename MidY>
void automationLineTo (juce::Path& path, float x0, float y0, float x1, float y1, MidY&& midY)
{
    if (std::abs (y1 - y0) > 1.5f)
    {
        const auto m = (float) midY();
        if (std::abs (m - y0) < 0.01f)
            path.lineTo (x1, y0);
        else if (std::abs (m - y1) < 0.01f)
            path.lineTo (x0, y1);
    }
    path.lineTo (x1, y1);
}

// Opens (or brings to front) the point editor window of an automation.
void openAutomationEditor (AudioEngine& engine, int automation);
// Round 190tc (FL 2026's Target links panel in that window): the main window shows where a target's control is ("Locate
// target link parameter": the Mixer at its insert and slot, the channel's window...), and selects an automation's clips in
// the Playlist ("Select automation clips in the playlist"). Unset: the buttons do nothing.
std::function<void (const AutomationTarget&)>& locateTargetHandler();
std::function<void (int automation)>& selectAutomationClipsHandler();
// the targets an automation clip drives, as its Target links list shows them (its links, else its one target; none for a
// live controller link)
std::vector<AutomationTarget> automationTargets (const Automation& a);
// --flparity190tctest / shots: the Target links panel of automation `automation`'s open window (nullptr: not open);
// press(button) with FL's order 0 + … 6 select; rows; adding / animating state
juce::Component* targetLinksPanelOf (int automation);
bool pressTargetLinksButton (int automation, int button, int row = -1);
struct TargetLinksState
{
    int rows = -1, selected = -1; // −1 rows: no window open for it
    bool adding = false, animating = false;
};
TargetLinksState targetLinksState (int automation);
void closeAutomationEditors();

// Round 177b: LYNX's modulators window (one list: shape, rate, phase, routes with their depth), and the parameter
// menu's "Modulate" submenu (LYNX's own controls only; after FL's items).
void openModulators (AudioEngine& engine);
void closeModulators();
std::unique_ptr<juce::Component> makeModulatorsPanel (AudioEngine& engine); // (--snapshot mode)
// Round 190ox: the parameter menu's "Modulate with" submenu (every control that can be modulated, hosted plugins' too):
// the modulators (ticked: routed here) and a new one of each kind.
void addModulationItems (juce::PopupMenu& menu, AudioEngine& engine, const AutomationTarget& target);
// A new modulator of `kind`, routed to `target` and placed on its channel / insert when given; its index.
int addModulator (AudioEngine& engine, ModKind kind, std::optional<AutomationTarget> target = {});

// Just the editor (for --snapshot mode).
std::unique_ptr<juce::Component> makeAutomationEditor (AudioEngine& engine, int automation);

// A parameter's menu items, in FL's order (REA round 143 / 146): Edit events in the pattern, Edit events in piano
// roll, Init song with this position, Delete initial value, Create automation clip; remote control: Link to MIDI
// controller, Override global link..., internal controllers, unlink.
// The parameter menu's automation and remote-control items; with `headers`, under FL's section titles "Automation" and
// "Remote control" (REA round 149 [EXEC]: FL's parameter menu).
void addAutomationItem (juce::PopupMenu& menu, AudioEngine& engine, const AutomationTarget& target, bool headers = false);
// round 190zp-c (C-automation 911a61): the hint-bar texts of those items (and of the MIDI controller submenu); called by them
void hintAutomationItems (juce::PopupMenu& menu);
// Opens the Piano roll with the target's pattern events in its bottom lane (the main window sets it).
extern std::function<void (const AutomationTarget&)> onEditEventsInPianoRoll;

// An output of a built-in controller that knobs can be linked to (Envelope / Keyboard Controller channels, Formula and
// Peak Controller mixer slots), as FL's "Link to controller" lists them.
struct ControllerOutput
{
    int track = -1, slot = 0, output = 0; // a mixer slot's controller effect, or
    int channel = -1;                     // a controller channel, or
    juce::String label;
    // round 190rt (issue #310): an automation clip (index into Song::automations) — FL lists every clip under
    // "Automation clips" in "Link to controller"'s Internal controller list
    int automation = -1;
};
std::vector<ControllerOutput> controllerOutputs (const Song& song);
// Drives `target` live from that output (replaces the target's previous controller link). An automation clip output
// links the clip to `target` as FL's Accept does: with `removeConflicts` (FL's "Remove conflicts", on by default) the
// clip drives `target` alone (its other targets go: a re-target), without it `target` joins the clip's target links.
void linkToController (AudioEngine& engine, const AutomationTarget& target, const ControllerOutput& source, bool removeConflicts = true);
// (the clip side: core/ClipLinks.h)
// "Link to internal controller" submenu.
void addControllerLinkItems (juce::PopupMenu& menu, AudioEngine& engine, const AutomationTarget& target);

// "MIDI CC #64 (Damper pedal (sustain))", "MIDI Channel 2 Aftertouch"… for a MIDI index (core/MidiControls.h).
juce::String midiParamLabel (int param);

// Submenu with the MIDI CCs, channel aftertouch and pitch bend a hosted plugin can be automated with (FL's wrapper).
void addMidiParameterItems (juce::PopupMenu& menu, AudioEngine& engine, const AutomationTarget& base);

// Submenu with a plugin's parameters (channel instrument or slot effect).
void addPluginParameterItems (juce::PopupMenu& menu, AudioEngine& engine, juce::AudioPluginInstance& plugin,
                              const AutomationTarget& base);

// Submenu with a Patcher's published parameters (round 171b, issue #65: the parameter inputs activated inside it,
// FL's record 1100), each with the automation / link items. Nothing when it publishes none.
void addPatcherParameterItems (juce::PopupMenu& menu, AudioEngine& engine, const PatcherDoc& doc, const AutomationTarget& base);
} // namespace lynx
