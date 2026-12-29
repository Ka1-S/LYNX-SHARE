#pragma once

#include "engine/AudioEngine.h"


namespace juce { bool lynxSwitchedOff (const char* name); } // (a fix's LYNX_FIX<n>=0, in a test only; cmake/LynxPatchJuce.cmake)

namespace lynx
{
// FL's Patcher editor (REA_rodada141): the node graph of a mixer slot (EffectKind::patcher) or of a Channel Rack
// generator (InstrumentKind::patcher). Add effects, instruments and plugins, cable audio, notes and control values
// between them and the "From LYNX" / "To LYNX" nodes, open each plugin's own editor.
namespace PatcherWindows
{
void openSlot (AudioEngine& engine, int track, int slot);
std::unique_ptr<juce::Component> makeSlotEditor (AudioEngine& engine, int track, int slot); // (the window's content)
std::unique_ptr<juce::Component> makeChannelEditor (AudioEngine& engine, int channel);
// round 190ld (--details190ldshot): a slot / channel editor's View › Activity / Latency / Performance with a test signal
// run through its running graph (false: none), and its View menu
bool runViewsForSnapshot (juce::Component& editor, bool activity, bool latency, bool performance, double seconds);
juce::PopupMenu viewMenuForSnapshot (juce::Component& editor);
void openChannel (AudioEngine& engine, int channel);
bool isChannelOpen (int channel);
void closeChannel (int channel);
// A node's own editor, as the Patcher opens it on a double-click (a plugin's window, a built-in node's editor); used by
// the Rack view (round 183c) for the devices of a rack's chains
void openNodeEditor (AudioEngine& engine, bool channel, int index, int slot, int node);
// Round 191ad (Discord, 0.1.34): a built-in effect node opens the editor its kind has in a mixer slot (Fruity Parametric
// EQ 2's, Fruity Limiter's...), as FL opens a module's own window; false = the node keeps the parameter list (the effects
// whose editor needs a mixer slot of its own: Edison, Newtone / Newtime, the Formula Controller, Facet EQ).
bool nodeOpensNativeEditor (const EffectSlot& fx);
// the switch of that change (LYNX_FIX191AD=0: every built-in effect node opens the parameter list, as in 0.1.34)
inline bool fix191adNodeEditors = ! juce::lynxSwitchedOff ("LYNX_FIX191AD");
// --patchershot: the Add plugin menu and the I/O nodes' menus (Events) of a Patcher, as images (round 162)
void shootMenus (AudioEngine& engine, bool channel, int index, int slot, std::function<void (const juce::Image&, const juce::String&)> save);
// --patchershot: every built-in node's editor (double-click / Open editor), as images by node index (round 165c)
void shootNodeEditors (AudioEngine& engine, bool channel, int index, int slot, std::function<void (const juce::Image&, int)> save);
// FL's Add plugin › Browse plugin database (round 162): the main window shows the Browser's Plugin database
// (set by the main window)...
extern std::function<void (bool generators)> onBrowsePluginDatabase;
// ...and the next generator / effect picked there goes into the Patcher that asked (true = taken). One pick only.
bool takeInstrumentFromBrowser (const ChannelDef& c);
bool takeEffectFromBrowser (const EffectSlot& fx);
} // namespace PatcherWindows
} // namespace lynx
