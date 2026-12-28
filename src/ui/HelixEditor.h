#pragma once

// The editor of Helix, LYNX's own wavetable synth (round 190ja, core/WavetableSynth.h). Laid out as Live's Wavetable
// device (Live 12.4 shots in /mnt/e/lynx-work/wavetable190ja/shots: sub column, oscillator with its table display,
// position and gain, filters with their response and routing, the modulation panel with Mod Sources / Matrix / MIDI /
// MPE, the global column), drawn by LYNX code. Two looks: Live's (the Clip-launch layout's Device View card) and LYNX's
// (the Pattern layout's channel window: LYNX's dark style, red accent). Every knob is automatable (its engine parameter);
// the tables and the matrix are the channel's state (undoable edits).

#include <functional>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx
{
class AudioEngine;
struct ChannelDef;
struct Song;

// the channel window's page (LYNX's look)
std::unique_ptr<juce::Component> makeHelixEditor (AudioEngine& engine, std::function<ChannelDef* (Song&)> locate, int channel);
// the Device View's card body (Live's look); its natural size is helixDeviceWidth × helixDeviceHeight
std::unique_ptr<juce::Component> makeHelixDevice (AudioEngine& engine, int channel);
constexpr int helixDeviceWidth = 1000, helixDeviceHeight = 178;
namespace helixcards
{
// adds Helix's card to the Device View (keeps the factory that was there for the other instruments)
void install();
// pictures (round 190ja shots): every Helix editor under `root` shows this modulation page (0 Mod Sources, 1 Matrix,
// 2 MIDI, 3 MPE; 4 Macros in LYNX's look, round 190ml), source tab (0 Amp … 4 LFO 2) and oscillator (0 / 1); returns how
// many it found
int showView (juce::Component& root, int modTab, int source, int osc);
// tests (round 192c): "Type in value..." of the shown control or matrix cell with this engine index, as its dialog's OK
// does it; false when it is not shown or the text is no value
bool typeInto (juce::Component& root, int index, const juce::String& typed);
// Helix+ 2 (round 190ml): the Device View card's Helix+ panel shown or hidden (every Helix card under `root`, and the
// next ones: its title-bar well); returns the cards found
int showPlusInCard (juce::Component& root, bool shown);
// Round 192c: the channel window opens Helix's new page (HelixPage.inc); off, or with LYNX_HELIX_PAGE=0 in the environment,
// the one before it, for comparing until that one goes. The Device View's card is not touched by it. Returns what was set.
bool useNewPage (bool on);
// tests: the parameters that the shown controls under `root` set or name in their right-click menu (automation, links)
std::vector<int> parametersShown (juce::Component& root);
struct PageView
{
    int page = 0;      // Sound, Effects, Modulation
    int source = 0;    // Osc 1 ... 3, Sub, Noise, Sample, Granular, Spectral
    int filter = 0;
    int modulator = 0; // Amp, Env 2, Env 3, LFO 1, LFO 2, Chaos 1, Chaos 2
    bool more = false; // every "More..." opened by hand
    bool grid = false; // the Modulation page's grid instead of its list
};
bool showPage (juce::Component& root, const PageView& view); // (false: no new page under `root`)
// "Add a modulation" with this target and source chosen (w::tgt, w::src): its menus' last step, for tests
bool addModulation (juce::Component& root, int target, int source);
struct ModulationList
{
    int number = 0, above = 0, rows = 0; // on the page's tab; the sound's own rows, above the line; all rows
};
ModulationList modulationList (juce::Component& root); // (tests; the Modulation page as a list)
bool followAutomation (juce::Component& root); // (what its timer does while it is on the screen, for tests)
// a preset was loaded into the channel: the page under `root` shows it (closed sections, a source that sounds) and stays on
// its page, so that presets can be compared there; false: no new page under `root`
bool presetLoaded (juce::Component& root);
// the channel window moved its preset box into its title bar: the page under `root` shows its own again
bool frameChanged (juce::Component& root);
void showAllControls (bool on);                              // (its button, for tests: not remembered)
// the table editor of oscillator `osc` (0…2) of a channel, as its window shows it (mode 0 Draw, 1 Harmonics; a frame)
std::unique_ptr<juce::Component> makeTableEditor (AudioEngine& engine, std::function<ChannelDef* (Song&)> locate, int channel, int osc, int mode = 0,
                                                  int frame = 0);
} // namespace helixcards
} // namespace lynx
