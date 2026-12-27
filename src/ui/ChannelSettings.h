#pragma once

#include <functional>
#include <optional>

#include "engine/AudioEngine.h"

namespace lynx
{
namespace wrappermenu
{
struct Spec;
}
// Round 190in (details190if R8): the Channel rack's items of FL's channel ▸ wrapper menu (Piano roll, Replace ▸,
// Delete..., Rename, color and icon..., Change color, Random color, Change icon...), for channel `channel`. The main
// window sets it; the channel and plugin windows call it.
std::function<void (int channel, wrappermenu::Spec&)>& channelWrapperItemsHandler();
// Sampler settings window for a channel (pitch, attack, release, reverse,
// "cut itself"), like FL's Channel settings. One window per channel.
void openChannelSettings (AudioEngine& engine, int channel);
// Shows insert `insert` in the Mixer (the main window sets it): a double-click on the channel window's TRACK box, as in FL.
std::function<void (int insert)>& openMixerInsertHandler();
// Shows a file in the Browser (the main window sets it): the sampler's "Locate sample in browser" button (round 190df).
std::function<void (const juce::File&)>& locateInBrowserHandler();
// Opens a file in a new channel of kind `kind` (the main window sets it): the Sampler waveform menu's "Open in new
// sampler channel" / "... Fruity Granulizer channel" (round 190ey, live check 190ew SMP-7).
std::function<void (const juce::File&, InstrumentKind kind)>& openInNewChannelHandler();
// The Sampler page's waveform menu inside `root` (round 190ey; the shot route); nullopt: no sampler page.
std::optional<juce::PopupMenu> samplerWaveMenu (juce::Component& root);
// The sampler page's File row inside `root` (round 190df; the shot route and its checks): the "Sample history" menu of
// its Load button (nullopt: no sampler page), and what its buttons do: 0 Load's wheel down, 1 Load's wheel up,
// 2 Locate sample in browser, 3 Remove sample. False: no sampler page.
std::optional<juce::PopupMenu> samplerHistoryMenu (juce::Component& root);
bool samplerFileRowPress (juce::Component& root, int button);
// The sampler page inside `root` (round 190dh; the shot route): turns a control as a user would ("pitch", "mul", "time",
// "loopStart", "loopEnd", "crossfade", "smpStart", "length", "useLoops", "pingPong", "keepOnDisk", "mode", "declick",
// "legacy", "zoom"; `shift`: Shift held), and reads what the page shows ("legacy", "keepOnDisk", "loopStart", "mode",
// "scroll"). False / empty: no sampler page.
bool samplerPageTurn (juce::Component& root, const juce::String& what, double value, bool shift = false);
juce::String samplerPageQuery (juce::Component& root, const juce::String& what);
// Round 190fs (shots, tests): the preset box of the channel window `root` (the ◀ name ▶ bar of an FL engine or a LYNX
// bank, LYNX's synth's "Presets..." box): its menu (nullopt: no box), "Save preset..." with `name` (no name box), and
// the preset it shows ("" = none).
std::optional<juce::PopupMenu> channelPresetMenu (juce::Component& root);
bool channelPresetSave (juce::Component& root, const juce::String& name);
juce::String channelPresetName (juce::Component& root);
// Round 192c: the same box for an instrument's own page (Helix): the list, the preset and the clicks are the window's bar's
// (in a page without such a window it works by itself; then it calls `onLoaded` after a preset was loaded)
std::unique_ptr<juce::Component> makeChannelPresetBox (AudioEngine& engine, int channel, std::function<void()> onLoaded = {});
// the window around the page `inPage` has that box itself, with the name in it, in the strip above the page (a window of its
// own; a docked one has the name and small arrows in its title bar)
bool channelPresetBoxAbove (const juce::Component& inPage);
void closeChannelSettings();
// FL's View › Align all channel editors (Shift+F12): every open channel editor moves to the focused one's place (else the
// selected channel's), and channel editors opened later come up there too (round 169k).
void alignAllChannelEditors (int selectedChannel);

// Channel button toggle (Channel Rack): which kinds have a settings window, and whether it is open.
bool hasChannelSettings (InstrumentKind kind) noexcept;
bool isChannelSettingsOpen (int channel);
void closeChannelSettings (int channel);

// The channel window on its "Miscellaneous functions" tab (FL's wrench tab: levels, polyphony, time, cut groups, arpeggiator); for a channel
// without a settings page (a hosted plugin whose plugin is not loaded) a window with that tab alone. A loaded hosted plugin
// shows the page as the third tab of its own window (round 191y: the Channel rack opens that one).
void openChannelMisc (AudioEngine& engine, int channel);

// Channel modulation window (cutoff/pitch envelopes and LFOs), for the synth or the sampler.
void openChannelModulation (AudioEngine& engine, int channel);

// Window content only (for --snapshot mode).
std::unique_ptr<juce::Component> makeChannelSettingsPanel (AudioEngine& engine, int channel);
std::unique_ptr<juce::Component> makeChannelModulationPanel (AudioEngine& engine, int channel);
// The Sampler's "Precomputed effects" panel (round 167h; normally a call-out from the Sampler settings).
std::unique_ptr<juce::Component> makeChannelPrecomputePanel (AudioEngine& engine, int channel);
// The whole channel window (REA round 143b): FL's header strip (tabs; On, Pan, Vol, Track) over the instrument page,
// the "Envelope / instrument settings" tab (synth, sampler) and the "Miscellaneous functions" tab. `tab` < 0 = that tab.
std::unique_ptr<juce::Component> makeChannelFrame (AudioEngine& engine, int channel, int tab = 0);
// Round 192c (checks): what the designed page `page` (the component with demo::ParamSource) paints again when the value of
// `param` changes, besides the parameter's own knob; none: all of it
std::optional<juce::RectangleList<int>> channelPagePlaces (juce::Component& page, const juce::String& param);
// (checks) the items that a designed page shows now, each with its own area; its pages (0: it has none), and one of them
// shown; the parameters that make items come and go, each with a value (0..1) inside every such range
struct ChannelPageItem
{
    int index = 0; // in the page's layout
    juce::String name;
    juce::Rectangle<int> area;
};
std::vector<ChannelPageItem> channelPageItems (juce::Component& page);
int channelPageItemCount (juce::Component& page);
int channelPageTabs (juce::Component& page);
void showChannelPageTab (juce::Component& page, int tab);
std::vector<std::pair<juce::String, float>> channelPageStates (juce::Component& page);
// (checks) true: a partial repaint skips the items that others take their font from, as it did before round 192c
bool& channelPageSkipsFonts() noexcept;
// the height of that window's channel header (tabs, pan / volume / pitch...) above the instrument's pages
int channelFrameHeaderHeight() noexcept;
// Round 190in (design190ia FW-7): FL's ON / PAN / VOL / PITCH / RANGE / TRACK strip of channel `channel` (the right part
// of the channel window's header), for a hosted instrument's wrapper header; `channelHeaderControlsWidth` wide.
std::unique_ptr<juce::Component> makeChannelHeaderControls (AudioEngine& engine, int channel);
// Round 191y: the channel's "Miscellaneous functions" page (the Misc tab's page: levels, polyphony, time, tracking, cut
// groups, arpeggiator, echo delay, root note), sized as on that tab, for a hosted plugin's window (FL's wrench tab there)
std::unique_ptr<juce::Component> makeChannelMiscPage (AudioEngine& engine, int channel);
// Round 191aa (checks): the controls of the channel Misc page inside `root` (makeChannelMiscPage, a channel window on
// its Misc tab), in reading order, after a refresh from the song: an id ("poly.max", "arp.direction5", ...), what it is
// ("knob", "box" = FL's number box, "slider", "toggle", "button", "titleButton" = in a section's title, "combo", "label",
// "keyboard"; "title" = a section's title, `tip` its text, `bounds` its title buttons' room), its name / caption, enabled,
// on, where, shown. Empty: no Misc page there.
struct MiscControlInfo
{
    juce::String id, type, tip;
    bool enabled = false, on = false;
    juce::Rectangle<int> bounds;
    bool visible = false;
};
std::vector<MiscControlInfo> miscPageControls (juce::Component& root);
juce::String miscPageBoxText (juce::Component& root, const juce::String& id); // a number box's text
bool clickMiscArpDirection (juce::Component& root, int button);                // FL's order: 0 off .. 5 random
// Round 191aa (checks): the tabs of the channel window inside `root`: each one's name and hint, in order
std::vector<std::pair<juce::String, juce::String>> channelFrameTabNames (juce::Component& root);
// Issue #466 (round 190wm, checks): the TRACK box's text and its hint bar value in that strip ({} when not found)
std::pair<juce::String, juce::String> channelTrackBoxForCheck (juce::Component& headerControls);
// Round 190in (shots): the channel window as it shows docked (LYNX's title bar with FL's ▸, the two-tone title and the
// presets), off the desktop, on tab `tab` (< 0 = Misc); and FL's ▸ wrapper menu of the channel window inside `root`.
std::unique_ptr<juce::Component> makeChannelWindowForShot (AudioEngine& engine, int channel, int tab);
bool setChannelWindowScaling (juce::Component& window, int percent); // (tests: the Scaling menu's choice; false: no channel window)
int channelWindowTabs (juce::Component& root); // (tests: how many tabs the channel window `root` has; 0: no channel window)
// Round 190zv-C1 (selftest pocketui190yz "supersaw"): FL Studio Mobile's SuperSaw page on its own 59 values (LYNX's order),
// whether `root` holds one (a Pocket SuperSaw channel window does), the parameters it holds, the controls tab `tab` shows in
// `state` (bit 0 = SuperSync on, bit 1 = the LFO in Tmp Sync), the text it shows for a parameter, a value set (made pages)
namespace sawpagecheck
{
std::unique_ptr<juce::Component> make (const std::vector<float>& values); // (empty: FLM's defaults)
bool hasPage (juce::Component& root);
std::vector<int> held (juce::Component& root);
int tabCount() noexcept;
int controlsOn (juce::Component& root, int tab, int state);
void showTab (juce::Component& root, int tab);
juce::String shownText (juce::Component& root, int param);
void setValue (juce::Component& root, int param, float v);
juce::StringArray squeezed();
juce::StringArray listOf (juce::Component& root, int param); // a drop-down stepper's options (Poly), else empty
} // namespace sawpagecheck
std::optional<juce::PopupMenu> channelWrapperMenu (juce::Component& root);
// Rollup 0.1.31 step 7 (PR #248, tests): whether the channel window `root`'s header strip shows (nullopt: no channel frame),
// and a press of the gear in its title bar (false: none; docked windows only)
std::optional<bool> channelWindowHeaderShown (juce::Component& root);
bool pressChannelHeaderGear (juce::Component& root);
// Round 190xw (tests): a press of FL's "-" Captionize in the docked channel window `root` (makeChannelWindowForShot);
// the window's new state (true: its caption alone), nullopt when `root` is no channel window
std::optional<bool> pressChannelCaptionize (juce::Component& root);
// Round 190pw (PR #259, tests): the channel window or frame inside `root` shows tab `tab` (< 0 = Misc), as a click on
// the tab does; false: no channel frame there
bool showChannelWindowTab (juce::Component& root, int tab);
int channelHeaderControlsWidth() noexcept;
// Issue #321 (round 190rv): FL's ON / MIX LEVEL of mixer slot `slot` of insert `track` (the right end of an effect's
// wrapper strip, FL's "Detailed settings"), for a hosted effect's wrapper header; `effectHeaderControlsWidth` wide.
std::unique_ptr<juce::Component> makeEffectHeaderControls (AudioEngine& engine, int track, int slot);
int effectHeaderControlsWidth() noexcept;
// The designed plugin page inside a channel window shows page `page` (screenshots, round 169h); returns the page count
// of its layout (0 = no pages)
int showChannelLayoutPage (juce::Component& frame, int page);

// A Patcher node's built-in generator (round 164f): the same pages as on a channel — the instrument's page and, for
// the synth and the sampler, the Envelope / instrument tab — editing the node `locate` finds. Null: no page for it.
bool hasNodeEditor (const ChannelDef& channel) noexcept;
std::unique_ptr<juce::Component> makeNodeChannelFrame (AudioEngine& engine, std::function<ChannelDef* (Song&)> locate);
// round 190zy-A: the designed plugin pages' static base picture (background, canvas, sections) on / off (off: drawn as
// before; the editor shots' base check), and how many pages inside `c` drew from it in their last paint
void setChannelPanelBasePicture (bool on);
int runChannelPanelBaseChecks (juce::Component& c); // (round 192b, checks: the deferred check of each page's base picture, now)
int channelPanelsUsingBasePicture (juce::Component& c);
// (checks, round 192b) what has become of the base picture of the designed page inside `c`, and why; none: `c` has no such page
struct ChannelBasePicture
{
    enum State { notAsked, waiting, used, differs, noGain }; // (noGain: elements drawn in their turn, and no cheaper with it)
    State state = notAsked;                // now (a page that isn't showing drops its picture at its next timer tick)
    State verdict = notAsked;              // what the last finished check decided
    int decisions = 0;                     // checks finished so far
    int elements = 0, inTurn = 0;          // the sections and wells that it could take; those of them drawn in their turn
    long long without = 0, with = 0;       // what the last check's two paints cost
    bool instructions = false;             // counted (else the clock's ticks)
};
std::optional<ChannelBasePicture> channelBasePicture (juce::Component& c);
// (checks) how many times any page has asked for its base picture since LYNX started, and how many checks have finished
std::pair<int, int> channelBasePictureTotals() noexcept;
// (checks) true: a page keeps its base picture whatever it costs, if its pixels are right
bool& channelBasePictureAlways() noexcept;
} // namespace lynx
