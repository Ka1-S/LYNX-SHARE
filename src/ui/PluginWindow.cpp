#include "core/EscClose.h"
#include "engine/SafeText.h"
#include "engine/SafeWrite.h"
#include "ui/WindowOwner.h"
#include "ui/PluginWindow.h"
#include "ui/PluginPicker.h"
#include "ui/PluginPresetMenu.h"
#include "ui/PluginThumbs.h"

#include <algorithm>
#include <map>

#if JUCE_WINDOWS
 #include <cwchar>
 #include <windows.h>
#endif

#include "core/CrashReport.h"
#include "core/FlControlMenus.h"
#include "core/MidiControls.h"
#include "core/EditorLimit.h"
#include "core/PinOnTop.h"
#include "core/PluginTitle.h"
#include "core/ResizeStorm.h"
#include "core/Preferences.h"
#include "core/FlWrapper.h"
#include "core/MixerOps.h"
#include "core/LastTweaked.h"
#include "core/LayoutStyle.h"
#include "engine/PluginHost.h"
#include "engine/PluginSandbox.h"
#include "engine/Text.h"
#include "platform/CrashGuard.h"
#include "platform/EditorClose.h"
#include "ui/I18n.h"
#include "ui/Icons.h"
#include "ui/NativeChild.h"
#include "ui/Notices.h"
#include "ui/LiveRemoteUi.h"
#include "ui/PluginHeader.h"
#include "ui/RemoteControl.h"
#include "ui/Workspace.h"
#include "ui/WrapperMenu.h"
#include "ui/WindowPlaces.h"
#include "ui/WindowHints.h"
#include "core/Discover.h" // round 191u (d2)
#if JUCE_LINUX || JUCE_BSD
 #include "ui/WindowHintsX11.h" // (round 190zy-C: the loading frame flushed before the editor is made)
#endif
#include "ui/QuickPick.h"
#include "ui/ChannelSettings.h"
#include "platform/Paths.h"
#include "platform/NativeEmbed.h"
#include "platform/ThreadInstructions.h"
#include "ui/Theme.h"

#if JUCE_WINDOWS
namespace juce
{
// cmake/LynxPatchJuce.cmake fix 15 (juce_events, Windows): the message loop's DispatchMessage through this hook
extern void (*lynxDispatchMessageHook) (const void*);
} // namespace juce
#endif

#if JUCE_LINUX || JUCE_WINDOWS
namespace juce::detail { bool dispatchNextMessageOnSystemQueue (bool returnIfNoPendingMessages); } // (round 190xd's check pumps the queue)
#endif

namespace lynx
{
namespace
{
// Round 190zy-C: LYNX_EDITOROPEN_TRACE=<file> appends, for each plugin window opened, the message thread's instructions
// (Linux) and milliseconds from the click (PluginWindows::open) to each step: the frame made, its first paint, the plugin's
// editor made, the editor in the frame, the first paint with it. Off without the variable (one environment read per open).
struct OpenTrace
{
    static OpenTrace& get()
    {
        static OpenTrace t;
        return t;
    }
    void begin (const juce::String& plugin)
    {
        file = juce::SystemStats::getEnvironmentVariable ("LYNX_EDITOROPEN_TRACE", {});
        if (file.isEmpty())
            return;
        if (counter == nullptr)
            counter = std::make_unique<platform::ThreadInstructions>();
        name = plugin;
        line = name;
        i0 = counter->now();
        t0 = juce::Time::getMillisecondCounterHiRes();
        waitingForEditorPaint = false;
    }
    void mark (const char* step)
    {
        if (file.isEmpty() || counter == nullptr)
            return;
        line << "\t" << step << "=" << juce::String ((juce::int64) (counter->now() - i0)) << "/" << juce::String (juce::Time::getMillisecondCounterHiRes() - t0, 1);
    }
    void end()
    {
        if (file.isEmpty())
            return;
        juce::File (file).appendText (line + "\n");
        file.clear();
    }
    juce::String file, name, line;
    std::unique_ptr<platform::ThreadInstructions> counter;
    long long i0 = 0;
    double t0 = 0.0;
    bool waitingForEditorPaint = false;
};

// Round 190xt (190xk finding): the keyboard focus to the plugin's own view inside `window` (Windows: the first child
// window of the editor that is not one of JUCE's; elsewhere the plugin's view takes it on its own click). True: given.
bool focusPluginViewIn (juce::Component& window)
{
   #if JUCE_WINDOWS
    auto* own = static_cast<HWND> (window.getWindowHandle());
    if (own == nullptr)
        return false;
    struct Find
    {
        HWND found = nullptr;
        static BOOL CALLBACK each (HWND h, LPARAM data)
        {
            auto& f = *reinterpret_cast<Find*> (data);
            wchar_t cls[64] = {};
            GetClassNameW (h, cls, 63);
            if (IsWindowVisible (h) && std::wcsncmp (cls, L"JUCE_", 5) != 0)
            {
                f.found = h;
                return FALSE;
            }
            return TRUE;
        }
    } find;
    EnumChildWindows (own, &Find::each, reinterpret_cast<LPARAM> (&find));
    if (find.found == nullptr)
        return false;
    SetFocus (find.found);
    return true;
   #else
    juce::ignoreUnused (window);
    return false;
   #endif
}

// FL's "Spare state" of a hosted plugin [PluginMenu Sparestate1] (the wrapper ▸ menu and the preset menu, round
// 190in): the kept state belongs to this plugin instance and is only flipped into the same plugin
std::map<const void*, juce::String>& spareKeptFor()
{
    static std::map<const void*, juce::String> kept;
    return kept;
}

bool hasSpareState (juce::AudioPluginInstance& plugin)
{
    const auto id = plugin.getPluginDescription().createIdentifierString();
    auto& kept = spareKeptFor();
    if (const auto it = kept.find (&plugin); it != kept.end() && it->second != id)
    {
        sparestate::shared().forget (&plugin);
        kept.erase (it);
    }
    return sparestate::shared().has (&plugin);
}

// (round 190gg: under the crash guard, callPluginFromUi; a crash switches the plugin off)
void storeSpareState (juce::AudioPluginInstance& plugin)
{
    juce::MemoryBlock state;
    if (readPluginStateFromUi (plugin, "storing its spare state", state) != PluginStateRead::ok)
        return; // (rounds 191p, 192a: not read: the spare state stays as it was, and the notice names the plugin)
    sparestate::shared().store (&plugin, { (const std::uint8_t*) state.getData(), (const std::uint8_t*) state.getData() + state.getSize() });
    spareKeptFor()[&plugin] = plugin.getPluginDescription().createIdentifierString();
}

void flipSpareState (AudioEngine& engine, juce::AudioPluginInstance& plugin)
{
    juce::MemoryBlock state;
    if (readPluginStateFromUi (plugin, "storing its spare state", state) != PluginStateRead::ok)
        return;
    if (const auto load = sparestate::shared().flip (&plugin, { (const std::uint8_t*) state.getData(),
                                                                (const std::uint8_t*) state.getData() + state.getSize() }))
    {
        callPluginFromUi (plugin, "loading its spare state", [&] { plugin.setStateInformation (load->data(), (int) load->size()); });
        engine.markModified();
    }
}

void toggleWrapperOption (AudioEngine& engine, const std::function<PluginRef* (Song&)>& find, juce::AudioPluginInstance* instance,
                          bool PluginRef::*option, bool recreates);

// FL's wrapper Processing › Connections, one column (round 188d, issue #114; FL 2026's page [UI fl188d a31, b23, k65],
// Fruity Wrapper FUN_0078df00 / FUN_00794c70 [DECOMP]): one row per plugin output (or input) with its LED (active),
// "n. name" and the value wheel ("---" = 0; wheel or vertical drag, double-click types a value) — a generator's
// output: the mixer track offset from the channel's insert; an effect's input / output: the sidechain index. The
// outputs column has the LED left and the wheel right; the inputs column is its mirror. Inactive rows are dimmed.
class ConnectionRows final : public juce::Component, public juce::TooltipClient
{
public:
    static constexpr int rowHeight = 27;
    bool inputSide = false;  // the inputs column (an effect's)
    bool generator = true;   // a generator's outputs (mixer track offsets) or an effect's rows (sidechain indexes)
    std::vector<PluginOutputInfo> outputs; // (the rows: outputs, or the inputs of the inputs column)
    std::function<PluginOutputRoute (int)> route;
    std::function<void (int, bool)> setActive;
    std::function<void (int, int)> setOffset;
    std::function<bool()> processInactive; // "Process inactive inputs and outputs": an inactive row is not dimmed

    int preferredHeight() const { return (int) outputs.size() * rowHeight + 4; }

    void paint (juce::Graphics& g) override
    {
        using namespace theme;
        for (int k = 0; k < (int) outputs.size(); ++k)
        {
            const auto r = route ? route (k) : PluginOutputRoute {};
            const auto active = on (k);
            const auto plays = active || (processInactive && processInactive()); // (FL [UI fl188d k29])
            const auto rowArea = rowBounds (k);
            // LED: the accent when active (FL's orange LED), hollow grey when not
            const auto led = ledBounds (k).toFloat();
            g.setColour (active ? colour::accent : colour::ledOff);
            g.fillEllipse (led);
            g.setColour (active ? colour::accentHover : colour::borderStrong);
            g.drawEllipse (led.reduced (0.5f), 1.0f);
            if (hot == k && hotPart == Part::led)
            {
                g.setColour (colour::textSecondary.withAlpha (0.7f));
                g.drawEllipse (led.expanded (2.0f), 1.0f);
            }
            auto text = inputSide ? rowArea.withTrimmedLeft (wheelWidth + 8).withTrimmedRight (24)
                                  : rowArea.withTrimmedLeft (ledBounds (k).getRight() - rowArea.getX() + 6).withTrimmedRight (wheelWidth + 10);
            g.setColour (plays ? colour::textPrimary : colour::textDisabled);
            g.setFont (font (type::body));
            g.drawFittedText (juce::String (k + 1) + ". " + label (k), text, juce::Justification::centredLeft, 1);
            const auto box = wheelBounds (k).toFloat();
            g.setColour (drawDigitDisplay (g, box, (hot == k && hotPart == Part::wheel) || dragRow == k, ! plays, true));
            g.setFont (font (type::body, true));
            g.drawText (r.offset == 0 ? juce::String ("---") : juce::String (r.offset),
                        box.withTrimmedRight ((float) digitMarksWidth + 2.0f).toNearestInt(), juce::Justification::centredRight, false);
        }
    }

    juce::String getTooltip() override
    {
        const auto k = hot;
        if (k < 0 || k >= (int) outputs.size())
            return {};
        const auto n = juce::String (k + 1);
        if (hotPart == Part::led)
        {
            if (inputSide)
                return on (k) ? tr ("Deactivate input {0}", { n }) : tr ("Activate input {0}", { n });
            return on (k) ? tr ("Deactivate output {0}", { n }) : tr ("Activate output {0}", { n });
        }
        if (hotPart == Part::wheel)
            return wheelHint (k);
        return {};
    }

    void mouseMove (const juce::MouseEvent& e) override { track (e.getPosition()); }
    void mouseExit (const juce::MouseEvent&) override
    {
        hot = -1;
        repaint();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        track (e.getPosition());
        if (hot < 0)
            return;
        if (hotPart == Part::led && setActive && route)
            setActive (hot, ! on (hot));
        else if (hotPart == Part::wheel && route)
        {
            dragRow = hot;
            dragStart = route (hot).offset;
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragRow < 0 || ! setOffset)
            return;
        // FL's wheel: up = more, one step per 4 pixels (Shift: finer)
        const auto step = e.mods.isShiftDown() ? 12 : 4;
        const auto value = juce::jlimit (-999, 999, dragStart - e.getDistanceFromDragStartY() / step);
        if (route && value != route (dragRow).offset)
            setOffset (dragRow, value);
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        dragRow = -1;
        repaint();
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        track (e.getPosition());
        if (hot < 0 || hotPart != Part::wheel || ! setOffset || ! route || w.deltaY == 0.0f)
        {
            Component::mouseWheelMove (e, w); // (the list scrolls)
            return;
        }
        setOffset (hot, juce::jlimit (-999, 999, route (hot).offset + (w.deltaY > 0.0f ? 1 : -1)));
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        track (e.getPosition());
        if (hot < 0 || hotPart != Part::wheel || ! route)
            return;
        const auto k = hot;
        auto* window = new juce::AlertWindow (wheelHint (k), {}, juce::MessageBoxIconType::NoIcon);
        window->addTextEditor ("value", juce::String (route (k).offset));
        window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<ConnectionRows> safe (this);
        window->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window, k] (int result) {
            if (result == 1 && safe != nullptr && safe->setOffset)
                safe->setOffset (k, juce::jlimit (-999, 999, window->getTextEditorContents ("value").trim().getIntValue()));
        }), true);
    }

private:
    enum class Part { none, led, name, wheel };
    bool on (int k) const { return route && route (k).isActive (outputs[(std::size_t) k].activeByDefault); }
    static constexpr int wheelWidth = 42;
    int hot = -1, dragRow = -1, dragStart = 0;
    Part hotPart = Part::none;

    juce::String wheelHint (int k) const
    {
        const auto n = juce::String (k + 1);
        if (generator)
            return tr ("Mixer track offset for output {0}", { n });
        return inputSide ? tr ("Sidechain index for input {0}", { n }) : tr ("Sidechain index for output {0}", { n });
    }
    juce::String label (int k) const
    {
        const auto& name = outputs[(std::size_t) k].name;
        return name.isNotEmpty() ? name : (inputSide ? tr ("Input {0}", { juce::String (k + 1) }) : tr ("Output {0}", { juce::String (k + 1) }));
    }
    // the column fills this component (the page places the inputs column left, the outputs column right)
    juce::Rectangle<int> rowBounds (int k) const { return { 4, 2 + k * rowHeight, juce::jmax (0, getWidth() - 8), rowHeight }; }
    juce::Rectangle<int> ledBounds (int k) const
    {
        return (inputSide ? rowBounds (k).removeFromRight (14) : rowBounds (k).removeFromLeft (14)).withSizeKeepingCentre (12, 12);
    }
    juce::Rectangle<int> wheelBounds (int k) const
    {
        return (inputSide ? rowBounds (k).removeFromLeft (wheelWidth) : rowBounds (k).removeFromRight (wheelWidth)).reduced (0, 3);
    }

    void track (juce::Point<int> p)
    {
        auto k = -1;
        auto part = Part::none;
        for (int i = 0; i < (int) outputs.size(); ++i)
            if (rowBounds (i).contains (p))
            {
                k = i;
                part = ledBounds (i).expanded (4).contains (p) ? Part::led : wheelBounds (i).contains (p) ? Part::wheel : Part::name;
            }
        if (k != hot || part != hotPart)
        {
            hot = k;
            hotPart = part;
            repaint();
        }
    }
};

// FL's plugin wrapper settings page (REA rounds 146a / 149), in LYNX's style with the tabs and groups of FL's wrapper
// form (Fruity Wrapper's DFM [DATA], FL 2026's page [EXEC]): Settings (Info with the latency, MIDI ports), Processing
// (Options) and Troubleshooting (Compatibility: the fixed buffers; Location). Options that re-create the plugin keep
// its state and close this window (open it again from the channel or the slot).
class WrapperSettingsPage final : public juce::Component, private juce::ChangeListener
{
public:
    // FL's Typing keyboard priority (the window caption's keyboard button, round 187a): on = the plugin gets keys first
    bool pluginKeysFirst() const
    {
        const auto* ref = cowRead ([&] { return find (const_cast<Song&> (engine.getSong())); });
        return ref == nullptr || ! ref->hostKeysFirst;
    }
    void setPluginKeysFirst (bool on)
    {
        engine.editSong ([this, on] (Song& song) {
            if (auto* ref = find (song))
                ref->hostKeysFirst = ! on;
        }, false);
        engine.markModified();
    }
    bool keysReachHost() const { return sandboxedPluginProcessId (plugin) == 0 && ! isSandboxedPluginDead (plugin); }

    bool hostProcessesKeys() const
    {
        const auto* ref = cowRead ([&] { return find (const_cast<Song&> (engine.getSong())); });
        return ref != nullptr && ref->hostKeysFirst && sandboxedPluginProcessId (plugin) == 0 && ! isSandboxedPluginDead (plugin);
    }

    // The channel whose plugin this is (-1: a mixer slot's, or gone)
    int channelIndex() const
    {
        auto& song = const_cast<Song&> (engine.getSong());
        const auto* ref = find (song);
        for (std::size_t c = 0; ref != nullptr && c < song.channels.size(); ++c)
            if (&song.channels[c].plugin == ref)
                return (int) c;
        return -1;
    }
    int channelMixerTrack (int channel) const
    {
        const auto& song = engine.getSong();
        return channel >= 0 && channel < (int) song.channels.size() ? song.channels[(std::size_t) channel].mixerTrack : -1;
    }

    WrapperSettingsPage (AudioEngine& e, std::function<PluginRef* (Song&)> f, juce::AudioPluginInstance& p, bool channel, int track = -1,
                         int slot = -1)
        : engine (e), find (std::move (f)), plugin (p), instrumentChannel (channel), mixerTrack (track), mixerSlot (slot)
    {
        const char* tabNames[] = { TR_NOOP ("Settings"), TR_NOOP ("Processing"), TR_NOOP ("Troubleshooting") };
        for (int t = 0; t < 3; ++t)
        {
            auto* b = tabs.add (new juce::TextButton (tr (tabNames[t])));
            b->setClickingTogglesState (false); // LYNX's tab look (as the channel window's): the shown one filled
            b->onClick = [this, t] { showTab (t); };
            addAndMakeVisible (b);
        }
        const auto& options = wrapperOptions();
        for (std::size_t i = 0; i < options.size(); ++i)
        {
            auto* t = toggles.add (new juce::ToggleButton (tr (options[i].label)));
            t->setTooltip (tr (options[i].hint));
            t->setColour (juce::ToggleButton::textColourId, theme::colour::textPrimary);
            t->setColour (juce::ToggleButton::tickColourId, theme::colour::accent);
            t->onClick = [this, i] {
                auto* en = &engine;
                auto fn = find;
                auto* inst = &plugin;
                const auto& o = wrapperOptions()[i];
                juce::MessageManager::callAsync ([en, fn, inst, member = o.member, re = o.recreates] { toggleWrapperOption (*en, fn, inst, member, re); });
            };
            addChildComponent (t);
        }
        for (auto* box : { &inPort, &outPort })
        {
            box->addItem (juce::String::fromUTF8 ("\xe2\x80\x94"), 1);
            for (int i = 0; i < 256; ++i)
                box->addItem (juce::String (i), i + 2);
            addChildComponent (box);
        }
        for (int st = 1; st <= 48; ++st)
            bendRange.addItem (juce::String (st), st);
        bendRange.setTooltip (tr ("The pitch bend range sent to the plugin (semitones)"));
        bendRange.onChange = [this] {
            // as the toggles beside it: the new instance takes the range, and starts from the current settings
            juce::MessageManager::callAsync ([en = &engine, fn = find, inst = &plugin, v = bendRange.getSelectedId()] {
                if (PluginWindows::isOpen (*inst))
                    PluginWindows::close (*inst);
                en->capturePluginStates();
                en->editSong ([fn, v] (Song& song) {
                    if (auto* ref = fn (song); ref != nullptr && v > 0)
                        ref->bendRange = v;
                });
            });
        };
        addChildComponent (bendRange);
        // round 190ao (pain point 12; LYNX's own, FL's wrapper has no velocity setting): how notes played into this
        // instrument from MIDI devices reach it. The first item follows Settings › MIDI › Velocity (the default)
        velocityMode.addItem (tr ("Follow the MIDI settings"), 1);
        velocityMode.addItem (tr ("As played"), 2);
        velocityMode.addItem (tr ("Soft (light playing sounds louder)"), 3);
        velocityMode.addItem (tr ("Hard (needs harder playing)"), 4);
        velocityMode.addItem (tr ("Fixed"), 5);
        velocityMode.setTooltip (tr ("Velocity of the notes played into this plugin from MIDI devices: the curve of the MIDI settings, "
                                     "or this plugin's own curve or fixed velocity"));
        velocityMode.onChange = [this] {
            engine.editSong ([fn = find, mode = velocityMode.getSelectedId() - 1] (Song& song) {
                if (auto* ref = fn (song); ref != nullptr && mode >= 0)
                    ref->velocityMode = prefs::clampPluginVelocityMode (mode);
            });
        };
        addChildComponent (velocityMode);
        for (int v = 1; v <= 127; ++v)
            fixedVelocity.addItem (juce::String (v), v);
        fixedVelocity.setTooltip (tr ("The velocity every played note gets (1 to 127)"));
        fixedVelocity.onChange = [this] {
            engine.editSong ([fn = find, v = fixedVelocity.getSelectedId()] (Song& song) {
                if (auto* ref = fn (song); ref != nullptr && v > 0)
                    ref->fixedVelocity = prefs::clampFixedVelocity (v);
            });
        };
        addChildComponent (fixedVelocity);
        inPort.setTooltip (tr ("MIDI input port number"));
        inPort.onChange = [this] { setPort (inPort.getSelectedId() - 2, false); };
        // FL's Output port: the notes the plugin sends out play the plugins on that input port (instruments in the
        // Channel rack that send MIDI)
        outPort.setTooltip (tr ("MIDI output port number: the notes this plugin sends play the plugins whose input port it is, and the MIDI output devices with this port (Settings › MIDI)"));
        outPort.onChange = [this] { setPort (outPort.getSelectedId() - 2, true); };
        outPort.setEnabled (channel && plugin.producesMidi());
        // FL's Info › Latency: what the plugin reports, or set by hand (menu: Reset, Set in ms / samples / beats)
        latency.setTooltip (tr ("Latency used by the delay compensation: what the plugin reports, or a value set by hand"));
        latency.onClick = [this] { showLatencyMenu(); };
        addChildComponent (latency);
        // FL's Settings › Options › "Bit size" (round 176a, Windows x64): which build of a plugin installed as both
        // 32-bit and 64-bit loads [UI fl36c]. Changing it re-creates the plugin with its state, like "Make bridged".
        bitSize.addItem (tr ("Native"), 1);
        bitSize.addItem (tr ("32 bit"), 2);
        bitSize.addItem (tr ("64 bit"), 3);
        bitSize.setTooltip (tr ("Which build of the plugin loads when both a 32-bit and a 64-bit one are installed"));
        bitSize.onChange = [this] {
            const auto value = bitSize.getSelectedId() == 2 ? 32 : bitSize.getSelectedId() == 3 ? 64 : 0;
            auto* ref = find (const_cast<Song&> (engine.getSong()));
            if (ref == nullptr || ref->bitSize == value)
                return;
            juce::MessageManager::callAsync ([en = &engine, fn = find, inst = &plugin, value] {
                if (PluginWindows::isOpen (*inst))
                    PluginWindows::close (*inst);
                en->capturePluginStates(); // the other build starts from the current settings
                en->editSong ([fn, value] (Song& song) {
                    if (auto* r = fn (song))
                        r->bitSize = value;
                });
            });
        };
        addChildComponent (bitSize);
        // Processing › Connections (round 188d): a generator's outputs, each to the insert its offset from the
        // channel's says. FL's header: Reset, Auto map outputs, the outputs glyph and Refresh at the right [UI fl188d].
        // An effect on an insert (FL [UI fl188d k65]): its inputs column too, each input's sidechain index into the
        // insert's inputs list (core/MixerOps.h insertInputs); input 2 is the side input LYNX feeds from the slot's
        // sidechain, which the index sets. Header: inputs glyph, Auto map inputs, Reset, Auto map outputs, outputs glyph.
        effectSlot = ! channel && mixerTrack > 0 && mixerSlot >= 0;
        connections = (channel && plugin.getTotalNumOutputChannels() > 0) || (effectSlot && plugin.getBusCount (true) > 0);
        outputRows.generator = channel;
        inputRows.inputSide = true;
        inputRows.generator = false;
        inputRows.outputs = effectSlot ? pluginInputs (plugin) : std::vector<PluginOutputInfo> {};
        inputRows.route = [this] (int k) { return inputRoute (k); };
        inputRows.setActive = [this] (int k, bool on) {
            editInputs ([k, on] (std::vector<PluginOutputRoute>& r) { r[(std::size_t) k].active = (std::int8_t) (on ? -1 : 0); });
        };
        inputRows.setOffset = [this] (int k, int v) {
            editInputs ([k, v] (std::vector<PluginOutputRoute>& r) { r[(std::size_t) k].offset = juce::jmax (0, v); });
        };
        inputRows.processInactive = outputRows.processInactive = [this] {
            auto* ref = find (const_cast<Song&> (engine.getSong()));
            return ref != nullptr && ref->processInactive;
        };
        columns.addAndMakeVisible (inputRows);
        columns.addAndMakeVisible (outputRows);
        autoMapIn.setButtonText (tr ("Auto map inputs"));
        autoMapIn.setTooltip (tr ("Assign all inputs incrementally"));
        // (FL's handler is the outputs' one, FUN_0078aea0 with Tag 0)
        autoMapIn.onClick = [this] {
            editInputs ([n = (int) inputRows.outputs.size()] (std::vector<PluginOutputRoute>& r) { autoMapOutputs (r, n); });
        };
        addChildComponent (autoMapIn);
        outputRows.outputs = pluginOutputs (plugin);
        outputRows.route = [this] (int k) {
            auto* ref = find (const_cast<Song&> (engine.getSong()));
            return ref != nullptr ? ref->outputRoute (k) : PluginOutputRoute {};
        };
        outputRows.setActive = [this] (int k, bool on) {
            // (stored as the plugin's own default when it is one: −1)
            const auto declared = outputRows.outputs[(std::size_t) k].activeByDefault;
            editRoutes ([k, on, declared] (std::vector<PluginOutputRoute>& r) { r[(std::size_t) k].active = (std::int8_t) (on == declared ? -1 : on ? 1 : 0); },
                        ! on); // FL [EXEC fl188d a38, b23, k19]: turning an LED off turns "Process inactive inputs and outputs" off
        };
        outputRows.setOffset = [this] (int k, int v) { editRoutes ([k, v] (std::vector<PluginOutputRoute>& r) { r[(std::size_t) k].offset = v; }); };
        connectionsView.setViewedComponent (&columns, false);
        connectionsView.setScrollBarsShown (true, false);
        connectionsView.setScrollBarThickness (8);
        addChildComponent (connectionsView);
        resetIo.setButtonText (tr ("Reset"));
        resetIo.setTooltip (tr ("Set all inputs and outputs to their default values"));
        // FL's Reset [EXEC]: every offset back to 0 ("---"); the LEDs stay as they are
        resetIo.onClick = [this] {
            editRoutes ([n = (int) outputRows.outputs.size()] (std::vector<PluginOutputRoute>& r) { resetOutputOffsets (r, n); });
            if (effectSlot)
                editInputs ([n = (int) inputRows.outputs.size()] (std::vector<PluginOutputRoute>& r) { resetOutputOffsets (r, n); });
        };
        addChildComponent (resetIo);
        autoMap.setButtonText (tr ("Auto map outputs"));
        autoMap.setTooltip (tr ("Assign all outputs incrementally"));
        // FL's Auto map outputs (FUN_0078aea0 [DECOMP], checked [EXEC]): from the first output's offset, one more for
        // each next output, inactive ones included
        autoMap.onClick = [this] {
            editRoutes ([n = (int) outputRows.outputs.size()] (std::vector<PluginOutputRoute>& r) { autoMapOutputs (r, n); });
        };
        addChildComponent (autoMap);
        {
            // FL's refresh glyph: a circular arrow
            juce::Path arrow;
            arrow.addCentredArc (0.0f, 0.0f, 6.0f, 6.0f, 0.0f, 0.6f, juce::MathConstants<float>::twoPi - 0.2f, true);
            juce::Path shape;
            juce::PathStrokeType (1.6f).createStrokedPath (shape, arrow);
            shape.addTriangle (2.2f, -8.8f, 6.8f, -5.2f, 1.6f, -2.6f);
            refreshIo.setShape (shape, true, true, false);
            refreshIo.setOutline (juce::Colours::transparentBlack, 0.0f);
            refreshIo.setColours (theme::colour::textSecondary, theme::colour::textPrimary, theme::colour::accent);
        }
        refreshIo.setTooltip (tr ("Refresh inputs and outputs (after a change in the plugin)"));
        refreshIo.onClick = [this] {
            outputRows.outputs = pluginOutputs (plugin);
            if (effectSlot)
                inputRows.outputs = pluginInputs (plugin);
            resized();
        };
        addChildComponent (refreshIo);
        locate.setButtonText (tr ("Locate"));
        locate.setTooltip (tr ("Show the plugin's file in the file manager"));
        locate.onClick = [this] { juce::File (plugin.getPluginDescription().fileOrIdentifier).revealToUser(); };
        addChildComponent (locate);
        engine.addChangeListener (this);
        refresh();
        showTab (0);
        setSize (preferredWidth, preferredHeight());
    }

    ~WrapperSettingsPage() override { engine.removeChangeListener (this); }

    static constexpr int preferredWidth = 520; // (round 190pw: the wrapper is this wide on this page, as FL's: 566 px in FL 2026)

    // (+ Options › Bit size where it applies; + the MIDI group's Velocity row for an instrument, round 190ao)
    // (round 190ks: + the MIDI group's "Record notes from the plugin window" row)
    // (round 190oh: + the GUI group, two rows)
    int preferredHeight() const { return (bridge32Supported() ? 474 : 410) + rowHeight + (instrumentChannel ? rowHeight : 0) + headerHeight + 2 * rowHeight + 16; }
    void selectTab (int t) { showTab (juce::jlimit (0, 2, t)); }

    void paint (juce::Graphics& g) override
    {
        using namespace theme;
        g.fillAll (colour::bg1);
        g.setColour (colour::textSecondary);
        g.setFont (font (type::caption));
        // the plugin's own version; nothing when it reports none (VST2's effGetVendorVersion 0 arrives as "0")
        if (const auto version = plugin.getPluginDescription().version.trim(); version.containsAnyOf ("123456789"))
            g.drawText (tr ("version {0}", { version }), getWidth() - 200, 8, 184, tabHeight, juce::Justification::centredRight);
        for (const auto& [area, title] : groups)
        {
            g.setColour (colour::bg2);
            g.fillRoundedRectangle (area.toFloat(), radius::md);
            g.setColour (colour::textSecondary);
            g.setFont (font (type::caption, true));
            g.drawText (caps (title), area.withHeight (headerHeight).reduced (10, 0), juce::Justification::centredLeft);
        }
        if (tab == 1 && connections && ! inputsGlyph.isEmpty()) // FL's inputs glyph: an arrow entering a box
        {
            const auto b = inputsGlyph.toFloat().withSizeKeepingCentre (14.0f, 12.0f);
            juce::Path p;
            p.addRoundedRectangle (b.getRight() - b.getWidth() * 0.55f, b.getY(), b.getWidth() * 0.55f, b.getHeight(), 2.0f);
            g.setColour (colour::textSecondary);
            g.strokePath (p, juce::PathStrokeType (1.4f));
            juce::Path arrow;
            arrow.startNewSubPath (b.getX(), b.getCentreY());
            arrow.lineTo (b.getX() + b.getWidth() * 0.62f, b.getCentreY());
            g.strokePath (arrow, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            juce::Path head;
            const auto tip = b.getX() + b.getWidth() * 0.66f;
            head.addTriangle (tip + 1.0f, b.getCentreY(), tip - 4.0f, b.getCentreY() - 4.0f, tip - 4.0f, b.getCentreY() + 4.0f);
            g.fillPath (head);
        }
        if (tab == 1 && connections && ! outputsGlyph.isEmpty()) // FL's outputs glyph: an arrow leaving a box
        {
            const auto b = outputsGlyph.toFloat().withSizeKeepingCentre (14.0f, 12.0f);
            juce::Path p;
            p.addRoundedRectangle (b.getX(), b.getY(), b.getWidth() * 0.55f, b.getHeight(), 2.0f);
            g.setColour (colour::textSecondary);
            g.strokePath (p, juce::PathStrokeType (1.4f));
            juce::Path arrow;
            arrow.startNewSubPath (b.getX() + b.getWidth() * 0.35f, b.getCentreY());
            arrow.lineTo (b.getRight(), b.getCentreY());
            g.strokePath (arrow, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            juce::Path head;
            head.addTriangle (b.getRight() + 1.0f, b.getCentreY(), b.getRight() - 4.0f, b.getCentreY() - 4.0f, b.getRight() - 4.0f, b.getCentreY() + 4.0f);
            g.fillPath (head);
        }
        g.setFont (font (type::body));
        for (const auto& [area, text, primary] : labels)
        {
            g.setColour (primary ? colour::textPrimary : colour::textSecondary);
            g.drawFittedText (text, area, juce::Justification::centredLeft, 1);
        }
    }

    void resized() override
    {
        groups.clear();
        labels.clear();
        auto area = getLocalBounds().reduced (10, 8);
        auto bar = area.removeFromTop (tabHeight);
        for (auto* t : tabs)
            t->setBounds (bar.removeFromLeft (juce::jmax (80, t->getBestWidthForHeight (tabHeight) + 16)));
        area.removeFromTop (8);
        for (auto* c : getChildren())
            if (! tabs.contains (dynamic_cast<juce::TextButton*> (c)))
                c->setVisible (false);

        auto group = [this] (juce::Rectangle<int>& from, int height, const juce::String& title) {
            auto r = from.removeFromTop (height);
            from.removeFromTop (8);
            groups.push_back ({ r, title });
            return r.withTrimmedTop (headerHeight).reduced (10, 4);
        };
        auto label = [this] (juce::Rectangle<int> r, const juce::String& text, bool primary = false) { labels.push_back ({ r, text, primary }); };
        auto show = [] (juce::Component& c, juce::Rectangle<int> r) {
            c.setBounds (r);
            c.setVisible (true);
        };

        if (tab == 0)
        {
            const auto d = plugin.getPluginDescription();
            auto info = group (area, headerHeight + 6 * rowHeight + 8, tr ("Info"));
            const std::pair<juce::String, juce::String> lines[] = {
                { tr ("Name"), d.name + (d.manufacturerName.isNotEmpty() ? " (" + d.manufacturerName + ")" : juce::String()) },
                { tr ("Type"), d.pluginFormatName + (d.isInstrument ? "  " + tr ("instrument") : "  " + tr ("effect")) + bitsText() },
                { tr ("Category"), d.category },
                { tr ("Inputs / outputs"), juce::String (plugin.getTotalNumInputChannels()) + " / " + juce::String (plugin.getTotalNumOutputChannels()) },
                { tr ("Parameters"), juce::String (plugin.getParameters().size()) },
            };
            for (const auto& [name, value] : lines)
            {
                auto row = info.removeFromTop (rowHeight);
                label (row.removeFromLeft (110), name);
                label (row, value, true);
            }
            auto row = info.removeFromTop (rowHeight);
            label (row.removeFromLeft (110), tr ("Latency"));
            show (latency, row.removeFromLeft (260).reduced (0, 2));

            int midiRows = 0;
            for (const auto& o : wrapperOptions())
                midiRows += juce::String (o.section) == "MIDI" ? 1 : 0;
            auto midi = group (area, headerHeight + (1 + midiRows + (instrumentChannel ? 1 : 0)) * rowHeight + 8, tr ("MIDI"));
            auto line = midi.removeFromTop (rowHeight);
            label (line.removeFromLeft (80), tr ("Input port"));
            show (inPort, line.removeFromLeft (70).reduced (0, 2));
            line.removeFromLeft (30);
            label (line.removeFromLeft (90), tr ("Output port"));
            show (outPort, line.removeFromLeft (70).reduced (0, 2));
            // FL's MIDI options (round 151): release velocity, the pitch bend range RPN (with its value), MOD X as
            // polyphonic aftertouch, All Notes Off on stop
            for (std::size_t i = 0; i < wrapperOptions().size(); ++i)
                if (juce::String (wrapperOptions()[i].section) == "MIDI")
                {
                    auto row = midi.removeFromTop (rowHeight);
                    if (wrapperOptions()[i].member == &PluginRef::sendBendRange)
                        show (bendRange, row.removeFromRight (70).reduced (0, 2));
                    show (*toggles[(int) i], row);
                }
            if (instrumentChannel) // LYNX's own per-plugin velocity, under FL's MIDI options (round 190ao)
            {
                auto row = midi.removeFromTop (rowHeight);
                label (row.removeFromLeft (80), tr ("Velocity"));
                show (velocityMode, row.removeFromLeft (250).reduced (0, 2));
                row.removeFromLeft (8);
                show (fixedVelocity, row.removeFromLeft (70).reduced (0, 2));
            }
            if (bridge32Supported())
            {
                auto options = group (area, headerHeight + rowHeight + 8, tr ("Options"));
                auto row = options.removeFromTop (rowHeight);
                label (row.removeFromLeft (80), tr ("Bit size"));
                show (bitSize, row.removeFromLeft (110).reduced (0, 2));
            }
            // FL's Settings › GUI (round 190oh, P3): "DPI aware", "Scale editor dimensions" (FL's other GUI boxes have
            // no LYNX behaviour and are left out, as the Processing / Troubleshooting tabs do)
            int guiRows = 0;
            for (const auto& o : wrapperOptions())
                guiRows += juce::String (o.section) == "GUI" ? 1 : 0;
            auto gui = group (area, headerHeight + guiRows * rowHeight + 8, tr ("GUI"));
            for (std::size_t i = 0; i < wrapperOptions().size(); ++i)
                if (juce::String (wrapperOptions()[i].section) == "GUI")
                    show (*toggles[(int) i], gui.removeFromTop (rowHeight));
        }
        else
        {
            const juce::String section = tab == 1 ? "Processing" : "Compatibility";
            int rows = 0;
            for (std::size_t i = 0; i < wrapperOptions().size(); ++i)
                rows += section == wrapperOptions()[i].section && ! hiddenOption (i) ? 1 : 0;
            auto box = group (area, headerHeight + rows * rowHeight + 8, tr (tab == 1 ? "Options" : "Compatibility"));
            for (std::size_t i = 0; i < wrapperOptions().size(); ++i)
                if (section == wrapperOptions()[i].section && ! hiddenOption (i))
                    show (*toggles[(int) i], box.removeFromTop (rowHeight).withTrimmedLeft (wrapperOptions()[i].needsFixed ? 22 : 0));
            outputsGlyph = inputsGlyph = {};
            if (tab == 1 && connections)
            {
                // the group's header line carries the buttons (FL: Reset, Auto map outputs, the glyph; Refresh at
                // the right); the rows scroll below
                auto r = area.withTrimmedBottom (2);
                groups.push_back ({ r, tr ("Connections") });
                auto header = r.removeFromTop (headerHeight + 6).reduced (10, 3);
                show (refreshIo, header.removeFromRight (26).reduced (4, 3));
                header.removeFromRight (effectSlot ? 6 : juce::jmax (0, header.getWidth() / 2 - 150));
                header.removeFromLeft (100); // (the group's caption)
                outputsGlyph = header.removeFromRight (22);
                header.removeFromRight (4);
                show (autoMap, header.removeFromRight (effectSlot ? juce::jmin (112, header.getWidth())
                                                                  : juce::jmin (juce::jmax (110, autoMap.getBestWidthForHeight (header.getHeight()) + 16), header.getWidth())));
                header.removeFromRight (4);
                show (resetIo, header.removeFromRight (effectSlot ? 56 : juce::jmax (56, resetIo.getBestWidthForHeight (header.getHeight()) + 16)));
                if (effectSlot)
                {
                    header.removeFromRight (4);
                    show (autoMapIn, header.removeFromRight (juce::jmin (juce::jmax (110, autoMapIn.getBestWidthForHeight (header.getHeight()) + 16), juce::jmax (0, header.getWidth() - 26))));
                    header.removeFromRight (4);
                    inputsGlyph = header.removeFromRight (22);
                }
                auto list = r.reduced (4, 4);
                show (connectionsView, list);
                const auto rows = juce::jmax (outputRows.preferredHeight(), inputRows.preferredHeight());
                columns.setSize (list.getWidth() - (rows > list.getHeight() ? 10 : 0), juce::jmax (list.getHeight(), rows));
                // FL: inputs in the left half, outputs from just left of the middle to the right edge
                const auto split = columns.getWidth() / 2 - 20;
                inputRows.setBounds (0, 0, juce::jmax (0, split - 30), columns.getHeight());
                outputRows.setBounds (split, 0, columns.getWidth() - split, columns.getHeight());
                inputRows.setVisible (effectSlot);
                outputRows.repaint();
                inputRows.repaint();
            }
            if (tab == 2)
            {
                auto where = group (area, headerHeight + rowHeight + 8, tr ("Location"));
                show (locate, where.removeFromRight (90).withHeight (rowHeight).reduced (0, 2));
                label (where.removeFromLeft (50).withHeight (rowHeight), tr ("Path"));
                label (where.withHeight (rowHeight), plugin.getPluginDescription().fileOrIdentifier, true);
            }
        }
        repaint();
    }

private:
    static constexpr int tabHeight = 24, headerHeight = 24, rowHeight = 24;

    // A 32-bit plugin always runs bridged: FL's Processing page has no "Make bridged" for it [UI fl25c vs fl34c]
    bool hiddenOption (std::size_t i) const
    {
        return wrapperOptions()[i].member == &PluginRef::separateProcess && isBridged32 (plugin);
    }

    // FL's Info › Type ends with the build and how it runs: "(32bit - bridged)", "(64bit - native)" [UI fl23c, fl33c]
    juce::String bitsText() const
    {
        if (! bridge32Supported())
            return {};
        if (isBridged32 (plugin))
            return "  (" + tr ("32bit - bridged") + ")";
        return "  (" + (sandboxedPluginProcessId (plugin) != 0 || isSandboxedPluginDead (plugin) ? tr ("64bit - bridged") : tr ("64bit - native")) + ")";
    }

    void showTab (int t)
    {
        tab = t;
        for (int k = 0; k < tabs.size(); ++k)
            tabs[k]->setToggleState (k == t, juce::dontSendNotification);
        resized();
    }

    void setPort (int value, bool output)
    {
        engine.editSong ([fn = find, value, output] (Song& song) {
            if (auto* ref = fn (song))
                (output ? ref->midiOutPort : ref->midiInPort) = value;
        });
    }

    double rate() const { return plugin.getSampleRate() > 0 ? plugin.getSampleRate() : 44100.0; }

    void setLatencyMs (float ms)
    {
        engine.editSong ([fn = find, ms] (Song& song) {
            if (auto* ref = fn (song))
                ref->latencyOverrideMs = ms;
        });
    }

    void showLatencyMenu()
    {
        // FL's latency menu [EXEC]: Reset, Set in ms, Set in samples, Set in beats (beats at the song's tempo)
        juce::PopupMenu menu;
        menu.addItem (tr ("Reset"), [this] { setLatencyMs (-1.0f); });
        auto ask = [this] (int unit) {
            auto* ref = find (const_cast<Song&> (engine.getSong()));
            const auto bpm = juce::jmax (10.0, (double) engine.getSong().bpm);
            const auto ms = ref != nullptr && ref->latencyOverrideMs >= 0.0f ? (double) ref->latencyOverrideMs
                                                                              : plugin.getLatencySamples() * 1000.0 / rate();
            const auto current = unit == 0 ? ms : unit == 1 ? ms * rate() / 1000.0 : ms * bpm / 60000.0;
            const char* titles[] = { TR_NOOP ("Latency in ms"), TR_NOOP ("Latency in samples"), TR_NOOP ("Latency in beats") };
            auto* window = new juce::AlertWindow (tr ("Latency"), tr (titles[unit]), juce::MessageBoxIconType::NoIcon);
            window->addTextEditor ("value", juce::String (current, unit == 1 ? 0 : 3));
            window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
            window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
            juce::Component::SafePointer<WrapperSettingsPage> safe (this);
            window->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window, unit, bpm] (int result) {
                if (result != 1 || safe == nullptr)
                    return;
                const auto v = juce::jmax (0.0, window->getTextEditorContents ("value").getDoubleValue());
                const auto ms = unit == 0 ? v : unit == 1 ? v * 1000.0 / safe->rate() : v * 60000.0 / bpm;
                safe->setLatencyMs ((float) juce::jlimit (0.0, 2000.0, ms));
            }), true);
        };
        menu.addItem (tr ("Set in ms..."), [ask] { ask (0); });
        menu.addItem (tr ("Set in samples..."), [ask] { ask (1); });
        menu.addItem (tr ("Set in beats..."), [ask] { ask (2); });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&latency));
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }

    // An effect's input k as the page shows it: the stored route; input 2 without a stored index shows the slot's
    // sidechain source (picked with LYNX's "SC" picker) as its index in the insert's inputs list
    PluginOutputRoute inputRoute (int k) const
    {
        const auto& song = engine.getSong();
        auto* ref = find (const_cast<Song&> (song));
        auto route = ref != nullptr && k < (int) ref->inputs.size() ? ref->inputs[(std::size_t) k] : PluginOutputRoute {};
        if (k == 1 && route.offset == 0 && mixerTrack < (int) song.mixer.size() && mixerSlot < (int) song.mixer[(std::size_t) mixerTrack].effects.size())
            if (const auto source = song.mixer[(std::size_t) mixerTrack].effects[(std::size_t) mixerSlot].sidechain; source > 0)
                route.offset = mixerops::sidechainIndexOf (song, mixerTrack, source);
        return route;
    }

    // One edit of an effect's inputs; input 2's index then sets the slot's sidechain source (FL's index → the insert
    // it picks; 0 or inactive: none)
    void editInputs (std::function<void (std::vector<PluginOutputRoute>&)> change)
    {
        const auto count = inputRows.outputs.size();
        std::vector<PluginOutputRoute> shown;
        for (int k = 0; k < (int) count; ++k)
            shown.push_back (inputRoute (k));
        engine.editSong ([fn = find, count, shown, change = std::move (change), t = mixerTrack, s = mixerSlot] (Song& song) {
            auto* ref = fn (song);
            if (ref == nullptr || count == 0)
                return;
            ref->inputs = shown;
            change (ref->inputs);
            if (count > 1 && t > 0 && t < (int) song.mixer.size() && s >= 0 && s < (int) song.mixer[(std::size_t) t].effects.size())
            {
                const auto& side = ref->inputs[1];
                const auto source = side.isActive (true) ? mixerops::sidechainIndexSource (song, t, side.offset) : -1;
                song.mixer[(std::size_t) t].effects[(std::size_t) s].sidechain = source > 0 && source != t ? source : -1;
            }
            trimOutputRoutes (ref->inputs);
        });
        inputRows.repaint();
    }

    // Processing › Connections: one edit of the outputs' routes (as many entries as the plugin has outputs)
    void editRoutes (std::function<void (std::vector<PluginOutputRoute>&)> change, bool stopProcessingInactive = false)
    {
        const auto count = outputRows.outputs.size();
        engine.editSong ([fn = find, count, change = std::move (change), stopProcessingInactive] (Song& song) {
            if (auto* ref = fn (song); ref != nullptr && count > 0)
            {
                if (ref->outputs.size() < count)
                    ref->outputs.resize (count);
                change (ref->outputs);
                trimOutputRoutes (ref->outputs);
                if (stopProcessingInactive)
                    ref->processInactive = false;
            }
        });
        outputRows.repaint();
    }

    void refresh()
    {
        auto* ref = find (const_cast<Song&> (engine.getSong()));
        if (ref == nullptr)
            return;
        const auto& options = wrapperOptions();
        for (std::size_t i = 0; i < options.size(); ++i)
        {
            toggles[(int) i]->setToggleState (ref->*(options[i].member), juce::dontSendNotification);
            toggles[(int) i]->setEnabled (! options[i].needsFixed || ref->fixedBuffers);
           #if ! JUCE_WINDOWS
            // (round 190oh: Windows' DPI awareness; elsewhere the editor follows the display's scale by itself)
            if (options[i].member == &PluginRef::dpiAware)
                toggles[(int) i]->setEnabled (false);
           #endif
        }
        // with Options › "Run plugins in a separate process" every plugin already runs bridged
        for (std::size_t i = 0; i < options.size(); ++i)
            if (options[i].member == &PluginRef::separateProcess && pluginSandboxEnabled())
                toggles[(int) i]->setToggleState (true, juce::dontSendNotification), toggles[(int) i]->setEnabled (false);
        bitSize.setSelectedId (ref->bitSize == 32 ? 2 : ref->bitSize == 64 ? 3 : 1, juce::dontSendNotification);
        inPort.setSelectedId (ref->midiInPort + 2, juce::dontSendNotification);
        bendRange.setSelectedId (ref->bendRange, juce::dontSendNotification);
        bendRange.setEnabled (ref->sendBendRange);
        outPort.setSelectedId (ref->midiOutPort + 2, juce::dontSendNotification);
        velocityMode.setSelectedId (prefs::clampPluginVelocityMode (ref->velocityMode) + 1, juce::dontSendNotification);
        fixedVelocity.setSelectedId (prefs::clampFixedVelocity (ref->fixedVelocity), juce::dontSendNotification);
        fixedVelocity.setEnabled (ref->velocityMode == prefs::pluginVelocityFixed);
        outputRows.repaint();
        inputRows.repaint();
        const auto reported = plugin.getLatencySamples();
        const auto text = ref->latencyOverrideMs >= 0.0f
                              ? tr ("{0} ms (set by hand)", { juce::String (ref->latencyOverrideMs, 2) })
                              : (reported > 0 ? tr ("{0} samples ({1} ms)", { juce::String (reported), juce::String (reported * 1000.0 / rate(), 1) })
                                              : tr ("none"));
        latency.setButtonText (text + juce::String::fromUTF8 ("  \xe2\x96\xbe"));
    }

    struct Label
    {
        juce::Rectangle<int> area;
        juce::String text;
        bool primary = false;
    };

    AudioEngine& engine;
    std::function<PluginRef* (Song&)> find;
    juce::AudioPluginInstance& plugin;
    juce::OwnedArray<juce::TextButton> tabs;
    juce::OwnedArray<juce::ToggleButton> toggles;
    juce::ComboBox inPort, outPort, bendRange, bitSize, velocityMode, fixedVelocity;
    juce::TextButton latency, locate;
    const bool instrumentChannel; // a Channel rack instrument: the MIDI group has LYNX's Velocity row
    // Processing › Connections (round 188d)
    bool connections = false;
    int mixerTrack = -1, mixerSlot = -1; // an effect's insert and slot (−1: a channel's generator)
    bool effectSlot = false;
    ConnectionRows inputRows, outputRows;
    juce::Component columns; // the two columns side by side, in the viewport
    juce::Viewport connectionsView;
    juce::TextButton resetIo, autoMap, autoMapIn;
    juce::Rectangle<int> inputsGlyph;
    juce::ShapeButton refreshIo { "refresh", {}, {}, {} };
    juce::Rectangle<int> outputsGlyph;
    int tab = 0;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> groups;
    std::vector<Label> labels;
};

// FL's Typing keyboard priority button in the plugin window's caption (FLEngine PluginForm.NewCaption.KeyboardFocusBtn,
// round 187a [UI shots/fl a00-a06]): a keyboard glyph left of the presets, bright while the plugin handles keys first
// (FL's default for a new plugin), dim when LYNX goes first; outlined under the mouse.
class KeyboardPriorityButton final : public juce::Button
{
public:
    KeyboardPriorityButton() : juce::Button ("Typing keyboard priority") { setClickingTogglesState (false); }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.5f);
        if (over || down)
        {
            g.setColour (theme::colour::textSecondary);
            g.drawRoundedRectangle (r, 4.0f, 1.2f);
        }
        const auto on = getToggleState() && isEnabled();
        g.setColour (on ? theme::colour::textPrimary : theme::colour::textDisabled);
        const auto side = juce::jmin (r.getWidth(), r.getHeight()) * 0.62f;
        auto key = juce::Rectangle<float> (side, side).withCentre (r.getCentre());
        g.drawRoundedRectangle (key, 1.5f, 1.2f);
        // the 3 x 3 grid of keys
        const auto cell = (key.getWidth() - 3.0f) / 3.0f;
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 3; ++col)
                g.fillRect (key.getX() + 1.5f + (float) col * cell + 0.6f, key.getY() + 1.5f + (float) row * cell + 0.6f, cell - 1.2f, cell - 1.2f);
    }
};

// Round 190ao (pain point 11, LYNX's own; FL has no pin): "Pin on top" at the right end of the wrapper header of a
// detached plugin window. A pushpin: upright and in the accent colour while the window is pinned, tilted and dim when not.
class PinButton final : public juce::Button
{
public:
    PinButton() : juce::Button ("Pin on top") { setClickingTogglesState (false); }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.5f);
        if (over || down)
        {
            g.setColour (theme::colour::textSecondary);
            g.drawRoundedRectangle (r, 4.0f, 1.2f);
        }
        const auto on = getToggleState() && isEnabled();
        juce::Path pin; // in a 16 x 16 box: cap, body, flange, needle
        pin.addRoundedRectangle (5.0f, 1.5f, 6.0f, 2.0f, 1.0f);
        pin.addRectangle (6.0f, 3.5f, 4.0f, 5.0f);
        pin.addRoundedRectangle (3.5f, 8.5f, 9.0f, 2.0f, 1.0f);
        pin.addRectangle (7.4f, 10.5f, 1.2f, 4.5f);
        const auto side = juce::jmin (r.getWidth(), r.getHeight()) * 0.78f;
        auto place = juce::AffineTransform::translation (-8.0f, -8.0f);
        if (! on)
            place = place.rotated (juce::MathConstants<float>::pi * 0.25f);
        place = place.scaled (side / 16.0f).translated (r.getCentreX(), r.getCentreY());
        g.setColour (! isEnabled() ? theme::colour::textDisabled : on ? theme::colour::accent : theme::colour::textSecondary);
        g.fillPath (pin, place);
    }
};

// Round 190ao: what a plugin window shows in place of the editor when its plugin went down (Bitwig turns the plugin's
// panel into a notice with "Reload plug-in"). Nothing reloads by itself: a plugin that crashes again shows this again.
class CrashNotice final : public juce::Component
{
public:
    CrashNotice()
    {
        reload.setButtonText (tr ("Reload"));
        reload.setColour (juce::TextButton::buttonColourId, theme::colour::accent);
        reload.onClick = [this] {
            if (onReload)
                onReload();
        };
        addAndMakeVisible (reload);
        // round 190gg (B1): from now on in a process of its own (shown when that is still possible)
        separate.onClick = [this] {
            if (onSeparate)
                onSeparate();
        };
        separate.setTooltip (PluginWindows::alwaysSeparateHint());
        addChildComponent (separate);
    }

    void setSeparate (std::function<void()> run, const juce::String& pluginName)
    {
        onSeparate = std::move (run);
        separate.setButtonText (tr ("Always run {0} in a separate process", { pluginName }));
        separate.setVisible (onSeparate != nullptr);
        resized();
    }

    void setPluginName (const juce::String& name)
    {
        title = tr ("{0} crashed and was switched off.", { name });
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace theme;
        g.fillAll (colour::bg1);
        auto r = getLocalBounds().reduced (16, 12);
        r.removeFromBottom (40);
        g.setColour (colour::textPrimary);
        g.setFont (font (type::body, true));
        g.drawFittedText (title, r.removeFromTop (r.getHeight() / 2), juce::Justification::centredBottom, 2);
        g.setColour (colour::textSecondary);
        g.setFont (font (type::body));
        g.drawFittedText (tr ("Reload starts it again with the settings from the last save or backup."), r.withTrimmedTop (4),
                          juce::Justification::centredTop, 3);
    }

    void resized() override
    {
        auto row = getLocalBounds().reduced (16, 12).removeFromBottom (28);
        if (! separate.isVisible())
        {
            reload.setBounds (row.withSizeKeepingCentre (140, 28));
            return;
        }
        const auto wide = juce::jmin (row.getWidth() - 148, separate.getBestWidthForHeight (28) + 24);
        row = row.withSizeKeepingCentre (140 + 8 + wide, 28);
        reload.setBounds (row.removeFromLeft (140));
        separate.setBounds (row.removeFromRight (wide));
    }

    std::function<void()> onReload, onSeparate;

private:
    juce::String title;
    juce::TextButton reload, separate;
};

// The window's content with FL's wrapper header: the plugin's editor, or the wrapper settings page (gear).
// Round 191y: FL 2026's three tabs for a channel's plugin [UI 191w gui/raw/s06, hints]: "Plugin editor" (the plugin's mark),
// "Plugin options" (the mark with a gear: the wrapper settings) and "Miscellaneous functions" (the wrench: the channel's
// Misc page, made the first time it is shown). A mixer slot's plugin has the first two, as FL's effect wrapper.
class WrappedEditor final : public juce::Component
{
public:
    WrappedEditor (juce::AudioProcessorEditor* e, AudioEngine& engine, std::function<PluginRef* (Song&)> find, juce::AudioPluginInstance& plugin,
                   bool channel, int scTrack = -1, int scSlot = -1)
        : engineRef (engine), hosted (plugin), sideTrack (scTrack), sideSlot (scSlot),
          editor (e), page (engine, std::move (find), plugin, channel, scTrack, scSlot), presets (plugin, [&engine] { engine.markModified(); })
    {
        // round 177b: a plugin with a sidechain input gets the picker in its header (the input is fed from the slot's
        // sidechain, engine/PluginHost.h PluginEffect::setSidechain)
        if (sideTrack >= 0 && sideSlot >= 0 && hasSideBus (plugin))
        {
            hasSidechain = true;
            addAndMakeVisible (sidechain);
            sidechain.setTooltip (tr ("Sidechain input: the insert this plugin's side input listens to. Picking one routes it here at level 0; it keeps its own outputs"));
            sidechain.onClick = [this] {
                pluginheader::showSidechainPicker (engineRef, sideTrack, sideSlot, &sidechain);
            };
            refreshSidechain();
        }
        addAndMakeVisible (presets); // FL's wrapper presets: ◀ ▶ and the menu (round 162d, issue #8)
        // round 190ao: the preset menu's "Play a note when a preset loads" (instruments of the Channel rack)
        if (channel)
            presets.onLoaded = [&engine, &plugin] {
                if (pluginpresetui::auditionOnLoad())
                    engine.auditionPreset (plugin);
            };
        // FL's Typing keyboard priority, left of the presets (issue #96 slice 2). A plugin in another process has its
        // own keyboard (FL: bridged plugins always take it), so there it stays greyed.
        addAndMakeVisible (keyboardPriority);
        keyboardPriority.setTooltip (tr ("Allow the plugin to handle keystrokes before the host does"));
        keyboardPriority.onClick = [this] {
            page.setPluginKeysFirst (! page.pluginKeysFirst());
            refreshKeyboardPriority();
        };
        refreshKeyboardPriority();
        // round 191u (d2): "Dock back" (the host gives it its action when it is a detached window that can dock: setDockBack)
        dockBack.setComponentID ("plugin.dockBack");
        dockBack.setFlat (true);
        dockBack.setIconSizing (0.62f, 14.0f);
        dockBack.setWantsKeyboardFocus (false);
        dockBack.setTooltip (tr ("Dock back: put this window back in the LYNX workspace"));
        dockBack.onClick = [this] {
            if (onDockBack)
                onDockBack();
        };
        addChildComponent (dockBack);
        // round 190ao: "Pin on top" (the host turns it on when it is a detached window: setPin)
        addChildComponent (pin);
        pin.onClick = [this] {
            if (onPin)
                onPin (! pin.getToggleState());
        };
        // round 191y: a channel's plugin gets FL's third tab, the channel's Misc page
        if (channel)
            miscChannel = page.channelIndex();
        hasMisc = miscChannel >= 0;
        for (auto* b : { &pluginTab, &settingsTab, &miscTab })
        {
            if (b == &miscTab && ! hasMisc)
                continue;
            // round 190in (design190ia FW-7): FL's 44 px icon tabs, as the channel window's
            b->setClickingTogglesState (false);
            b->setFlat (true);
            b->setCorners (false, false);
            b->setOnColour (theme::colour::bg5);
            b->setIconColourWhenOn (theme::colour::ledOn);
            b->setIconColour (theme::colour::textSecondary);
            b->setIconSizing (0.5f, 22.0f);
            b->setWantsKeyboardFocus (false);
            addAndMakeVisible (b);
        }
        // round 191y: FL's tab names (its hints "Plugin editor", "Plugin options", "Miscellaneous functions"), then what each holds;
        // screen readers get the name and the explanation (as the channel window's tabs, round 190yv)
        pluginTab.setComponentID ("plugin.tab.editor");
        settingsTab.setComponentID ("plugin.tab.options");
        miscTab.setComponentID ("plugin.tab.misc");
        pluginTab.setTitle (tr ("Plugin editor"));
        pluginTab.setDescription (tr ("The plugin's own editor"));
        pluginTab.setTooltip (tr ("Plugin editor") + ": " + tr ("The plugin's own editor"));
        settingsTab.setTitle (tr ("Plugin options"));
        settingsTab.setDescription (tr ("Plugin wrapper settings: processing, bridging and MIDI options"));
        settingsTab.setTooltip (tr ("Plugin options") + ": " + tr ("Plugin wrapper settings: processing, bridging and MIDI options"));
        miscTab.setTitle (tr ("Miscellaneous functions"));
        miscTab.setDescription (tr ("Miscellaneous functions: levels, polyphony, time, tracking, cut groups, arpeggiator, echo delay"));
        miscTab.setTooltip (tr ("Miscellaneous functions: levels, polyphony, time, tracking, cut groups, arpeggiator, echo delay"));
        // FL's ▸ wrapper menu (round 190in, R8): in the strip until a docked frame takes it into its title strip
        addAndMakeVisible (menuArrow);
        menuArrow.onClick = [this] {
            if (onWrapperMenu)
                onWrapperMenu (menuArrow);
        };
        // FW-7: a channel's plugin shows FL's ON / PAN / VOL / PITCH / RANGE / TRACK at the right, as FL's wrapper does
        if (channel)
            if (const auto index = page.channelIndex(); index >= 0)
                if ((channelControls = makeChannelHeaderControls (engine, index)) != nullptr)
                    addAndMakeVisible (*channelControls);
        // issue #321 (round 190rv): a mixer slot's plugin shows FL's ON / MIX LEVEL at the right, as FL's effect wrapper does
        if (! channel && scTrack >= 0 && scSlot >= 0)
            if ((effectControls = makeEffectHeaderControls (engine, scTrack, scSlot)) != nullptr)
                addAndMakeVisible (*effectControls);
        pluginTab.onClick = [this] { show (editorPage); };
        settingsTab.onClick = [this] { show (optionsPage); };
        miscTab.onClick = [this] { show (miscPage); };
        if (editor != nullptr)
            addAndMakeVisible (editor.get());
        else
            loadingText = tr ("Loading {0}...", { plugin.getName() }); // (round 190zy-C: the editor comes a moment later)
        addChildComponent (page);
        addChildComponent (notice);
        notice.setPluginName (plugin.getName());
        pluginTab.setToggleState (true, juce::dontSendNotification);
        fitEditor();
    }

    ~WrappedEditor() override
    {
        editor = nullptr; // the editor goes first (the plugin may be released right after the window)
    }

    bool isHeaderCollapsed() const noexcept { return headerCollapsed; }

    // round 190qw: a theme change may switch the Soft look, whose header is slimmer
    void lookAndFeelChanged() override
    {
        if (laidOutHeader != currentHeaderHeight())
        {
            laidOutHeader = currentHeaderHeight();
            fitShownPage();
            resized();
        }
    }
    int laidOutHeader = 46; // (the strip height the window was last sized for)

    void setHeaderCollapsed (bool collapsed)
    {
        if (headerCollapsed == collapsed)
            return;
        headerCollapsed = collapsed;
        const auto visible = ! headerCollapsed;
        pluginTab.setVisible (visible);
        settingsTab.setVisible (visible);
        miscTab.setVisible (visible && hasMisc);
        menuArrow.setVisible (visible && ! presetsInTitle);
        if (channelControls != nullptr)
            channelControls->setVisible (visible);
        if (effectControls != nullptr)
            effectControls->setVisible (visible);
        pin.setVisible (visible && onPin != nullptr);
        dockBack.setVisible (visible && onDockBack != nullptr);
        sidechain.setVisible (visible && hasSidechain);
        keyboardPriority.setVisible (visible);
        if (! presetsInTitle)
            presets.setVisible (visible);
        fitShownPage();
        resized();
    }

    bool isEditorResizable() const { return editor != nullptr && editor->isResizable(); }

    // Round 190zy-C (owner decision L4 A, ledger C-pluginWrapper 820578): the wrapper shown at once with "Loading <plugin>..."
    // in the editor's place; the host makes the plugin's editor once that has been painted and hands it over here. The
    // window takes the editor's size, as when it opened with it; `keepSize`: a resizable editor fills the size the window
    // has now (the size kept with the project, as a window opened with it was given)
    bool isLoading() const noexcept { return editor == nullptr && loadingText.isNotEmpty(); }
    bool hasLoadingSize() const { return getWidth() == juce::jmax (minimumWidth(), loadingWidth) && getHeight() == loadingHeight + currentHeaderHeight(); }
    std::function<void()> onLoadingPainted; // (once, from the first paint of the loading body)
    void attachEditor (juce::AudioProcessorEditor* e, bool keepSize)
    {
        loadingText.clear();
        editor.reset (e);
        if (editor == nullptr)
            return;
        // (hidden until show() decides: a VST3 view waiting for its window is shown by EditorHost, round 190xd)
        addChildComponent (editor.get());
        if (keepSize)
        {
            const juce::ScopedValueSetter<bool> keep (keepingSize, true);
            show (shownTab);
        }
        else
            show (shownTab);
        repaint();
    }
    bool hostProcessesKeys() const { return page.hostProcessesKeys(); }
    // the tab shown: 0 Plugin editor, 1 Plugin options, 2 Miscellaneous functions (a channel's plugin only; else the editor)
    void showPage (int tab) { show (tab == miscPage && ! hasMisc ? editorPage : juce::jlimit (0, 2, tab)); }
    int shownPage() const noexcept { return shownTab; }
    bool hasMiscTab() const noexcept { return hasMisc; }
    void openPresetMenu() { presets.openMenu(); } // (tests / shots)

    // round 190ao: the pin of a detached window. `available` false: shown greyed (a plugin in a separate process: its
    // editor is a window of that process)
    void setPin (std::function<void (bool)> set, bool available)
    {
        onPin = std::move (set);
        pin.setVisible (onPin != nullptr);
        pin.setEnabled (available);
        pin.setTooltip (available ? tr ("Always on top: keep this window above LYNX SHARE's other windows") // (round 190qw, 190qx §2.1: the video
                                  : tr ("Always on top is not available for a plugin in a separate process")); // window's name too)
        resized();
    }
    void showPinned (bool on) { pin.setToggleState (on, juce::dontSendNotification); }
    // round 191u (item d2, LYNX extra "plugins.popOutButton"): a detached window's way back into the workspace, beside the pin
    // (null: hidden; a plugin that can't dock has none)
    void setDockBack (std::function<void()> dock)
    {
        onDockBack = std::move (dock);
        dockBack.setVisible (onDockBack != nullptr && ! headerCollapsed);
        resized();
    }

    // round 190ao: the plugin went down (the window's timer): the notice with "Reload" takes the editor's place
    void setDown (bool isDown, std::function<void()> reload, std::function<void()> separate = {}, const juce::String& pluginName = {})
    {
        if (isDown == down)
            return;
        down = isDown;
        notice.onReload = std::move (reload);
        notice.setSeparate (std::move (separate), pluginName); // (round 190gg, B1)
        show (shownTab);
    }
    bool isDown() const noexcept { return down; }
    // the host's items (Detached, Pin on top) come last, after FL's spare state and parameter items (round 190df)
    void setMenuExtension (std::function<void (juce::PopupMenu&)> extend)
    {
        presets.extendMenu = [this, extend = std::move (extend)] (juce::PopupMenu& menu) {
            const auto channel = page.channelIndex();
            const auto base = channel >= 0 ? AutomationTarget { AutomationTargetKind::channelParam, channel, 0, 0 }
                              : sideTrack >= 0 && sideSlot >= 0 ? AutomationTarget { AutomationTargetKind::effectParam, sideTrack, sideSlot, 0 }
                                                                : AutomationTarget {};
            addPluginWrapperItems (menu, engineRef, hosted, base);
            if (extend)
            {
                menu.addSeparator();
                extend (menu);
            }
        };
    }

    void refreshKeyboardPriority()
    {
        keyboardPriority.setEnabled (page.keysReachHost());
        keyboardPriority.setToggleState (page.pluginKeysFirst(), juce::dontSendNotification);
    }

    // FL's Auto select linked modules (round 187a): the channel and the mixer insert this window belongs to
    std::pair<int, int> linked() const
    {
        if (sideTrack >= 0)
            return { -1, sideTrack };
        const auto channel = page.channelIndex();
        return { channel, page.channelMixerTrack (channel) };
    }

    // the picker's label follows the slot's side input (the window's timer)
    void refreshSidechain()
    {
        if (! sidechain.isVisible())
            return;
        const auto& song = engineRef.getSong();
        juce::String source;
        if (sideTrack < (int) song.mixer.size() && sideSlot < (int) song.mixer[(std::size_t) sideTrack].effects.size())
            source = pluginheader::sidechainSourceText (song, song.mixer[(std::size_t) sideTrack].effects[(std::size_t) sideSlot]);
        const auto text = tr ("SC") + ": " + (source.isNotEmpty() ? source : tr ("None")) + juce::String::fromUTF8 (" \xe2\x96\xbe");
        if (text != sidechain.getButtonText())
        {
            sidechain.setButtonText (text);
            sidechain.setToggleState (source.isNotEmpty(), juce::dontSendNotification);
        }
    }

    void paint (juce::Graphics& g) override
    {
        // round 190zy-C: the editor on its way (see attachEditor)
        if (OpenTrace::get().waitingForEditorPaint && editor != nullptr)
        {
            OpenTrace::get().waitingForEditorPaint = false;
            juce::MessageManager::callAsync ([] { // (after this paint)
                OpenTrace::get().mark ("editor_painted");
                OpenTrace::get().end();
            });
        }
        if (isLoading() && ! settings && ! down)
        {
            if (onLoadingPainted)
                juce::MessageManager::callAsync ([] { OpenTrace::get().mark ("frame_painted"); });
            const auto body = getLocalBounds().withTrimmedTop (currentHeaderHeight());
            g.setColour (theme::colour::bg1);
            g.fillRect (body);
            g.setColour (theme::colour::textSecondary);
            g.setFont (theme::font (theme::px (14.0f))); // (round 191i, K-a11yVision 224258: Text size reaches it)
            g.drawFittedText (loadingText, body.reduced (12), juce::Justification::centred, 2);
            if (onLoadingPainted)
                juce::MessageManager::callAsync ([done = std::exchange (onLoadingPainted, nullptr)] { done(); });
        }
        // round 190in (FW-7): FL's 46 px strip, as the channel window's (bg3, a line under it, a line after each tab)
        const auto hh = currentHeaderHeight();
        if (hh > 0)
        {
            g.setColour (theme::colour::bg3);
            g.fillRect (getLocalBounds().removeFromTop (hh));
            g.setColour (theme::colour::border);
            g.fillRect (0, hh - 1, getWidth(), 1);
            for (auto* t : { &pluginTab, &settingsTab, &miscTab })
                if (t != &miscTab || hasMisc)
                    g.fillRect (t->getRight(), 0, 1, hh - 1);
        }
    }

    // round 190in (FW-5 / R8): a docked frame shows the presets and the ▸ menu in its title strip
    void movePresetsTo (juce::Component& titleOwner)
    {
        presetsInTitle = true;
        menuArrow.setVisible (false);
        presets.setTitleLook (true);
        titleOwner.addAndMakeVisible (presets);
        fitShownPage(); // (round 190pw: the strip's minimum width shrank)
        resized();
    }
    juce::Component& presetComponent() noexcept { return presets; }
    pluginpresetui::PresetBar& presetBar() noexcept { return presets; }
    std::function<void (juce::Component&)> onWrapperMenu;
    int channelIndex() const { return page.channelIndex(); }

    void resized() override
    {
        auto area = getLocalBounds();
        const auto hh = currentHeaderHeight();
        if (hh > 0)
        {
            auto header = area.removeFromTop (hh - 1);
            if (menuArrow.isVisible())
                menuArrow.setBounds (header.removeFromLeft (20).withSizeKeepingCentre (20, 24));
            pluginTab.setBounds (header.removeFromLeft (44));
            header.removeFromLeft (1);
            settingsTab.setBounds (header.removeFromLeft (44));
            if (hasMisc)
            {
                header.removeFromLeft (1);
                miscTab.setBounds (header.removeFromLeft (44));
            }
            header.removeFromLeft (9);
            if (channelControls != nullptr)
            {
                channelControls->setBounds (header.removeFromRight (channelHeaderControlsWidth()));
                header.removeFromRight (4);
            }
            if (effectControls != nullptr) // (FL's right end; LYNX's pin and side-chain picker go left of it)
            {
                effectControls->setBounds (header.removeFromRight (effectHeaderControlsWidth()));
                header.removeFromRight (2);
            }
            header = header.withSizeKeepingCentre (header.getWidth(), 26);
            if (pin.isVisible())
            {
                pin.setBounds (header.removeFromRight (26));
                header.removeFromRight (4);
            }
            if (dockBack.isVisible())
            {
                dockBack.setBounds (header.removeFromRight (26));
                header.removeFromRight (4);
            }
            if (sidechain.isVisible())
            {
                sidechain.setBounds (header.removeFromRight (juce::jmin (150, juce::jmax (0, header.getWidth() - 160))));
                header.removeFromRight (6);
            }
            keyboardPriority.setBounds (header.removeFromLeft (26));
            header.removeFromLeft (4);
            if (! presetsInTitle)
                presets.setBounds (header.removeFromLeft (juce::jmin (presets.preferredWidth(), header.getWidth())));
        }
        page.setBounds (area);
        if (misc != nullptr)
            misc->setBounds (area);
        notice.setBounds (area);
        if (editor != nullptr && ! settings && ! down)
        {
            const juce::ScopedValueSetter<bool> guard (laying, true);
            // (round 192a: the window took the view's own size, limitsRested: the view is given no other one, not even the pixel
            // more under the strip's line; one that answers every size with another would never be whole)
            const auto taken = followingLimits && editor->getWidth() == getWidth() && editor->getHeight() == getHeight() - hh;
            if (editor->isResizable() && ! taken)
                editor->setBounds (area);
            else
                editor->setTopLeftPosition (area.getPosition());
        }
        limitsAwait = awayFromLimits();
        if (limitsAwait)
        {
            if (! followingLimits)
                limitSteps.laidOut (juce::Time::getMillisecondCounterHiRes(), buttonHeld());
            awaitRest();
        }
    }

    // round 192a: a resizable view with limits of its own (a VST3's least size or fixed ratio) answers the size it is given with
    // another one, while it is laid out: once the pulling is over the window takes that size, else it cut the view off or left a
    // gap. Never while a button is held, where its host says no (a maximised window, a docked one at the workspace's edge), or
    // more than LimitSteps::most times for one pull.
    std::function<bool (int, int)> mayTakeSize; // the host's answer for a size of this component
    bool isFollowingLimits() const noexcept { return followingLimits; }
    static std::function<bool()>& buttonHeldForTest()
    {
        static std::function<bool()> held;
        return held;
    }
    // the moment the size has been at rest for a while; true: the window took a step
    bool limitsRested()
    {
        if (! limitsAwait)
            return false;
        if (buttonHeld())
        {
            limitSteps.laidOut (juce::Time::getMillisecondCounterHiRes(), true);
            awaitRest();
            return false;
        }
        limitsAwait = false;
        if (! awayFromLimits() || (mayTakeSize && ! mayTakeSize (juce::jmax (minimumWidth(), editor->getWidth()), editor->getHeight() + currentHeaderHeight()))
            || ! limitSteps.take (juce::Time::getMillisecondCounterHiRes()))
            return false;
        const juce::ScopedValueSetter<bool> following (followingLimits, true);
        fitEditor();
        return true;
    }

    void childBoundsChanged (juce::Component* child) override
    {
        // round 190rk: a resizable editor that answers every fit with a slightly different size of its own (LSP at a UI
        // scale of 150 %, Linux) kept the window and the editor resizing each other for ever: past a burst, the window
        // stops following until the editor is quiet again (core/ResizeStorm.h)
        if (child == editor.get() && ! laying && ! settings && ! down
            && (! editor->isResizable() || resizeStorm.allow (juce::Time::getMillisecondCounterHiRes())))
            fitEditor();
    }

private:
    // round 190in (FW-5 / FW-7): FL's 46 px strip; ▸, two 44 px tabs (round 191y: three for a channel's plugin), the
    // keyboard button, the presets
    // round 190qw (queue item 67): an effect's strip is 36 px in the Soft look (Options › Theme › Appearance); a channel's keeps
    // FL's 46 px, where its ON / PAN / VOL / PITCH / TRACK captions sit under the knobs
    int headerHeight() const noexcept { return theme::soft() && channelControls == nullptr && effectControls == nullptr ? 36 : 46; }
    // the window is at least as wide as its strip needs (round 190pw, PR #259: only what the strip shows: a docked
    // frame's title strip holds the ▸ and the presets, and a strip hidden by the gear needs nothing), so a small editor
    // never squeezes the tabs, the keyboard button or a channel's ON / PAN / VOL ... TRACK
    int minimumWidth() const
    {
        if (headerCollapsed)
            return 1;
        auto width = 44 + 1 + 44 + (hasMisc ? 1 + 44 : 0) + 9 + 30;
        if (! presetsInTitle)
            width += 20 + 250 + 4;
        if (channelControls != nullptr)
            width += channelHeaderControlsWidth() + 4;
        if (effectControls != nullptr)
            width += effectHeaderControlsWidth() + 2;
        return width;
    }
    AudioEngine& engineRef;
    juce::AudioPluginInstance& hosted; // (round 190df: the plugin menu's spare state and parameter items)
    int sideTrack = -1, sideSlot = -1;
    juce::TextButton sidechain;
    KeyboardPriorityButton keyboardPriority;
    PinButton pin;
    std::function<void (bool)> onPin;
    IconButton dockBack { "dockBack", Icon::dock }; // (round 191u, d2)
    std::function<void()> onDockBack;

    void fitEditor()
    {
        if (down) // (the notice: at least a readable size, the editor's when that is larger)
            setSize (juce::jmax (minimumWidth(), getWidth()), juce::jmax (150 + currentHeaderHeight(), getHeight()));
        else if (keepingSize)
            return; // (round 190zy-C: a resizable editor arriving in a window of a kept size fills it: resized())
        else if (isLoading()) // (round 190zy-C: the loading body until the editor comes)
            setSize (juce::jmax (minimumWidth(), loadingWidth), loadingHeight + currentHeaderHeight());
        else if (editor != nullptr)
        {
            // PR #259: a fixed-size editor (most VST2/VST3 UIs) never stretches to fill the header's width, so a window
            // forced wider than the strip needs just left blank space beside it. Round 190pw: the floor stays for an
            // editor narrower than the strip (it would squeeze the tabs and the channel's controls), but minimumWidth()
            // counts only what the strip shows: docked (the presets in the title strip) a channel's is 364 px
            const auto w = juce::jmax (minimumWidth(), editor->getWidth());
            setSize (w, editor->getHeight() + currentHeaderHeight());
        }
    }

    // the window's size for the page it shows (PR #259: FL's wrapper is the size of its shown tab; round 191y: FL 2026's
    // window takes each of the three tabs' own size [UI 191w s06 / s08 / s09])
    void fitShownPage()
    {
        if (shownTab == optionsPage) // (its own width: the page itself is laid out to the window's, round 190pw)
            setSize (juce::jmax (minimumWidth(), WrapperSettingsPage::preferredWidth), page.preferredHeight() + currentHeaderHeight());
        else if (shownTab == miscPage && misc != nullptr) // (the channel window's Misc tab size)
            setSize (juce::jmax (minimumWidth(), miscSize.x), miscSize.y + currentHeaderHeight());
        else
            fitEditor();
    }

    int currentHeaderHeight() const noexcept { return headerCollapsed ? 0 : headerHeight(); }

public:
    bool showsEditor() const noexcept { return ! settings && ! down; } // (round 190xd)

private:

    static constexpr int editorPage = 0, optionsPage = 1, miscPage = 2;

    void show (int tab)
    {
        if (tab == miscPage && misc == nullptr && hasMisc) // (made the first time: a window that never shows it pays nothing)
        {
            if ((misc = makeChannelMiscPage (engineRef, miscChannel)) != nullptr)
            {
                misc->setComponentID ("plugin.page.misc");
                miscSize = { misc->getWidth(), misc->getHeight() };
                addChildComponent (*misc);
            }
        }
        if (tab == miscPage && misc == nullptr)
            tab = editorPage;
        shownTab = tab;
        settings = tab != editorPage;
        pluginTab.setToggleState (tab == editorPage, juce::dontSendNotification);
        settingsTab.setToggleState (tab == optionsPage, juce::dontSendNotification);
        miscTab.setToggleState (tab == miscPage, juce::dontSendNotification);
        page.setVisible (tab == optionsPage);
        if (misc != nullptr)
            misc->setVisible (tab == miscPage);
        notice.setVisible (down && ! settings);
        if (editor != nullptr)
        {
            // (round 190xd: a VST3 view waiting for its window's native window is shown by EditorHost, not here)
            editor->setVisible (! settings && ! down && ! (bool) editor->getProperties()["lynxAttachDeferred"]);
            // A plugin editor embedded as a native child window (VST3 / LV2 through JUCE's XEmbedComponent and CLAP /
            // VST2 through NativeEmbed on Linux) is not unmapped when its component is hidden: it stayed over the
            // Wrapper settings page and made it unreachable (issue #8; round 191y: the Misc page the same). Moving it outside
            // the window clips it away on every platform; resized() puts it back.
            if (settings || down)
                editor->setTopLeftPosition (-12000, -12000); // (X11 positions are 16-bit, also when scaled)
        }
        fitShownPage();
        resized();
        if (editor != nullptr)
            followNativeChildren (*editor);
    }

    // JUCE's XEmbedComponent only moves its X window when it is itself moved, not when a parent (the editor) is:
    // tell every one inside the editor (round 162d)
    static void followNativeChildren (juce::Component& c)
    {
       #if JUCE_LINUX || JUCE_BSD
        if (auto* x = dynamic_cast<juce::XEmbedComponent*> (&c))
            x->updateEmbeddedBounds();
       #endif
        for (auto* child : c.getChildren())
            followNativeChildren (*child);
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor;
    juce::String loadingText; // (round 190zy-C: not empty while the editor is on its way)
    bool keepingSize = false;
public:
    static constexpr int loadingWidth = 420, loadingHeight = 220; // (the loading body when no size was kept)
private:
    WrapperSettingsPage page;
    CrashNotice notice;
    pluginpresetui::PresetBar presets;
    // round 191y: FL's names and icon meanings (the plugin's mark; the mark with a gear; the wrench), LYNX's own icons
    IconButton pluginTab { tr ("Plugin editor"), Icon::pluginPicker }, settingsTab { tr ("Plugin options"), Icon::pluginOptions },
        miscTab { tr ("Miscellaneous functions"), Icon::wrench };
    std::unique_ptr<juce::Component> misc; // (round 191y: the channel's Misc page, once shown)
    juce::Point<int> miscSize;
    int miscChannel = -1, shownTab = editorPage;
    bool hasMisc = false;
    wrappermenu::MenuArrow menuArrow;
    std::unique_ptr<juce::Component> channelControls; // (a channel's plugin: FL's ON / PAN / VOL / PITCH / RANGE / TRACK)
    std::unique_ptr<juce::Component> effectControls;  // (a mixer slot's plugin: FL's ON / MIX LEVEL, issue #321)
    bool settings = false, laying = false, down = false, presetsInTitle = false;
    bool headerCollapsed = false, hasSidechain = false;
    ResizeStorm resizeStorm; // (round 190rk: see childBoundsChanged)

    // round 192a: see limitsRested
    LimitSteps limitSteps;
    std::uint32_t limitsTurn = 0;
    bool limitsAwait = false, followingLimits = false;
    static bool buttonHeld() { return buttonHeldForTest() ? buttonHeldForTest()() : juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown(); }
    // the view has another size than its place in the window. (Two pixels are rounding at a UI scale; a view narrower than the
    // strip needs keeps its size in a wider window)
    bool awayFromLimits() const
    {
        if (editor == nullptr || ! editor->isResizable() || settings || down)
            return false;
        const auto wider = editor->getWidth() - getWidth(), taller = editor->getHeight() - (getHeight() - currentHeaderHeight());
        return std::abs (taller) > 2 || (std::abs (wider) > 2 && (wider > 0 || getWidth() > minimumWidth()));
    }
    void awaitRest()
    {
        juce::Timer::callAfterDelay (200, [safe = juce::Component::SafePointer<juce::Component> (this), this, turn = ++limitsTurn] {
            if (safe != nullptr && turn == limitsTurn)
                limitsRested();
        });
    }
};

// Issue #116: FL's docked plugin windows (developer switch, ui/NativeChild.h). The desktop that hosts them, and whether
// one plugin's editor opens detached: always for a plugin in another process (its window belongs to that process) and
// without the switch; else the PluginRef's "Detached" (FL's plugin menu).
Workspace*& dockWorkspace()
{
    static Workspace* w = nullptr;
    return w;
}

bool canDock (const juce::AudioPluginInstance& plugin)
{
    return nativechild::dockingEnabled() && dockWorkspace() != nullptr && ! isSandboxedPlugin (plugin);
}

// FL's wrapper Settings › GUI (round 190oh, P3) for the editor about to open: its plugin's PluginRef, or nullptr
const PluginRef* editorRef (const PluginWindows::WrapperContext& context)
{
    return context.engine != nullptr && context.find ? context.find (const_cast<Song&> (context.engine->getSong())) : nullptr;
}

// "DPI aware" off (Windows; a plugin in LYNX's own process): the editor and the window around it are made in a
// DPI-unaware context, so Windows draws them at 96 dpi and stretches them to the display's scale — the whole window,
// as JUCE's plugin host does it (a DPI-unaware child inside LYNX's per-monitor-aware windows would need every
// container window made for mixed hosting). Such a window is always a window of its own (it can't dock).
bool dpiUnawareEditor (const juce::AudioPluginInstance& plugin, const PluginWindows::WrapperContext& context)
{
   #if JUCE_WINDOWS
    const auto* ref = editorRef (context);
    return ref != nullptr && ! ref->dpiAware && ! isSandboxedPlugin (plugin);
   #else
    juce::ignoreUnused (plugin, context);
    return false;
   #endif
}

// Round 190ye (190yd finding: an ARA editor's "Detached" opened no window of its own): an editor with no plugin entry in
// the song (an ARA plugin's editor: the ARA host owns that instance, not a channel or a slot) keeps the Detached choice
// here, for this run, keyed by the instance and its window title (a later instance at the same address with another
// title is not taken for it). Plugins of the song keep theirs in the project, as before.
std::map<const juce::AudioPluginInstance*, juce::String>& detachedWithoutEntry()
{
    static std::map<const juce::AudioPluginInstance*, juce::String> chosen;
    return chosen;
}

bool hasSongEntry (const PluginWindows::WrapperContext& context)
{
    return context.engine != nullptr && context.find && context.find (const_cast<Song&> (context.engine->getSong())) != nullptr;
}

bool opensDetached (const juce::AudioPluginInstance& plugin, const PluginWindows::WrapperContext& context, const juce::String& title = {})
{
    if (! canDock (plugin) || dpiUnawareEditor (plugin, context))
        return true;
    if (context.engine != nullptr && context.find)
        if (const auto* ref = context.find (const_cast<Song&> (context.engine->getSong())))
            return ref->detached;
    const auto& chosen = detachedWithoutEntry();
    const auto it = chosen.find (&plugin);
    return it != chosen.end() && (title.isEmpty() || it->second == title);
}

// --selftest (round 190ye): an editor with no entry in the song keeps Detached for this run, for its own window title
juce::String detachedWithoutEntryCheckImpl (juce::AudioPluginInstance& plugin)
{
    const PluginWindows::WrapperContext none;
    if (! canDock (plugin))
        return "OK"; // (no docked editors here: every editor opens detached)
    if (opensDetached (plugin, none, "A"))
        return "docked by default: no";
    detachedWithoutEntry()[&plugin] = "A";
    const auto chosen = opensDetached (plugin, none, "A"), other = opensDetached (plugin, none, "B");
    detachedWithoutEntry().erase (&plugin);
    const auto back = opensDetached (plugin, none, "A");
    return chosen && ! other && ! back ? juce::String ("OK")
                                       : "chosen " + juce::String ((int) chosen) + ", other title " + juce::String ((int) other) + ", after Attached " + juce::String ((int) back);
}

void setDetachedAndReopen (juce::AudioPluginInstance& plugin, bool detached, bool store = true);
void closeHostOf (const juce::AudioPluginInstance* plugin); // (round 190zy-C: EditorHost::finishLoading)

// Round 192a (issue #567, Linux since 0.1.35): JUCE's LV2 editor puts the plugin's own view in only when it is told of its
// parents while it is on the screen, and takes it out when it is told while it is not. An editor that is made visible
// later, inside a window already open (after "Loading <plugin>...", back from the options page, a docked frame shown again),
// was never told: its window stayed black. This tells it each time it comes on the screen. (The other formats' editors watch
// their visibility themselves.)
struct Lv2ViewShown final : juce::ComponentMovementWatcher
{
    explicit Lv2ViewShown (juce::Component& editor) : ComponentMovementWatcher (&editor) {}
    void componentVisibilityChanged() override
    {
        if (auto* editor = getComponent(); editor != nullptr && editor->isShowing())
            editor->parentHierarchyChanged();
    }
    void componentMovedOrResized (bool, bool) override {}
    void componentPeerChanged() override {}
    using ComponentMovementWatcher::componentMovedOrResized;
    using ComponentMovementWatcher::componentVisibilityChanged;
};

// What a plugin editor's host does, whether it is a window of its own (detached) or a frame docked in the desktop: it
// keeps the plugin alive while it is open, makes the editor (with FL's wrapper header when there is an engine) and
// follows the editor's gestures and moves (Last tweaked, automation recording, the picker's thumbnail).
class EditorHost : private juce::AudioProcessorListener, private juce::Timer
{
    std::shared_ptr<void> owner; // (first member: released last, after the editor)

public:
    // `deferEditor` (round 190zy-C, owner decision L4 A): with FL's wrapper (an engine), the frame opens with "Loading
    // <plugin>..." and the plugin's editor is made once that has been painted (finishLoading)
    EditorHost (std::shared_ptr<void> keepAlive, juce::AudioPluginInstance& p, const juce::String& t, PluginWindows::WrapperContext c,
                bool deferEditor = false)
        : owner (std::move (keepAlive)), plugin (p), title (t), context (c)
    {
        // round 190zs (#522): the format once, while the plugin is known to be up (a plugin that crashes later is never
        // called again, not even for its description)
        formatTag = juce::String (plugintitle::formatTag (p.getPluginDescription().pluginFormatName.toStdString(), isBridged32 (p)));
        shown = composeTitle();
        setSandboxedEditorTitle (p, shown); // (a plugin in a separate process: its own window's title)
        crashguard::note (("opening the editor of " + plugin.getName()).toStdString()); // session breadcrumb (round 111)
        loading = deferEditor && c.engine != nullptr && c.find;
        juce::AudioProcessorEditor* editor = nullptr;
        if (! loading)
        {
            editor = plugin.createEditorIfNeeded();
            if (editor == nullptr)
                editor = new juce::GenericAudioProcessorEditor (plugin); // plugin without a UI
            crashguard::note (("editor open: " + plugin.getName()).toStdString());
            editorResizable = editor->isResizable();
            shownEditor = editor;
            watchLv2View (*editor);
        }
        // (issue #96: as in FL, what it leaves unused plays the typing keyboard. A plugin in another process has its
        // own keyboard: issue #99 is that case, this path stays away from it.)
        if (sandboxedPluginProcessId (plugin) == 0 && ! isSandboxedPluginDead (plugin))
        {
            if (editor != nullptr)
                listenForKeysPluginLeaves (*editor);
            keysFromPluginView = true; // (the window marks itself: SecondaryKeyForwarder hands it what the view leaves)
        }
        thumbKey = plugin.getPluginDescription().createIdentifierString().toStdString();
        if (c.engine != nullptr && c.find) // FL's wrapper header and settings page (round 146a)
        {
            auto* wrapped = new WrappedEditor (editor, *c.engine, c.find, plugin, c.channel, c.track, c.slot);
            // FL's plugin menu ends with "Detached" (issue #116); a detached window then has LYNX's "Pin on top"
            wrapped->setMenuExtension ([this] (juce::PopupMenu& menu) {
                if (canDock (this->plugin))
                    addDetachedItem (menu);
                addPinItem (menu);
            });
            wrapped->onWrapperMenu = [this] (juce::Component& anchor) { showWrapperMenu (anchor); }; // (round 190in, R8)
            content.reset (wrapped);
        }
        else
            content.reset (editor);
        // round 190xd (crash class "attachPluginWindow <- PluginWindows::open", 6 machines since 0.1.32, Waves H-Delay on
        // 0.1.34): JUCE attaches a VST3 view to its native window the moment the editor first counts as showing. Shown
        // with its window, that was inside the window's setVisible, before the native window itself was shown (JUCE
        // sends the visibility message first), or with no native window yet in a docked frame on its way to the
        // desktop. The view waits hidden until the host's native window exists and is on the screen, one message
        // turn later (revealEditorWhenReady)
        if (editor != nullptr && attachDeferred (plugin))
        {
            editor->setVisible (false);
            editor->getProperties().set ("lynxAttachDeferred", true);
            ++deferredAttachCount();
        }
    }

    // Round 190zy-C: the editor of a frame that opened loading is made now (once its "Loading" body was painted, or when
    // something needs the editor: a test, a shot), under the crash guard as PluginWindows::open made it before. A plugin
    // that crashes making it is switched off (the "Plugin crashed" prompt follows) and the frame closes. Message thread.
    void finishLoading()
    {
        if (! loading || editorClosed)
            return;
        loading = false;
        auto* wrapped = dynamic_cast<WrappedEditor*> (shownContent);
        if (wrapped == nullptr)
            return;
        wrapped->onLoadingPainted = nullptr;
        ++loadedLaterCount();
        // the "Loading" body on the screen before the plugin keeps the message thread busy
        if (auto* peer = hostComponent().getPeer())
            peer->performAnyPendingRepaintsNow();
       #if JUCE_LINUX || JUCE_BSD
        if (windowhints::x11::available())
            windowhints::x11::flush();
       #endif
        applyWindowIconNow (hostComponent()); // (the window's icon, left for now: see the PluginWindow)
        crashguard::note (("making the editor of " + plugin.getName()).toStdString());
        OpenTrace::get().mark ("before_editor");
        if (! callPluginFromUi (plugin, "making its editor", [this] { plugin.createEditorIfNeeded(); }))
        {
            closeHostOf (&plugin);
            return;
        }
        OpenTrace::get().mark ("editor_made");
        juce::AudioProcessorEditor* editor = plugin.getActiveEditor();
        if (editor == nullptr)
            editor = new juce::GenericAudioProcessorEditor (plugin); // plugin without a UI
        crashguard::note (("editor open: " + plugin.getName()).toStdString());
        editorResizable = editor->isResizable();
        shownEditor = editor;
        watchLv2View (*editor); // (before it goes into the window)
        if (keysFromPluginView)
            listenForKeysPluginLeaves (*editor);
        if (attachDeferred (plugin)) // (round 190xd: its view attaches a message turn after it is in the window)
        {
            editor->setVisible (false);
            editor->getProperties().set ("lynxAttachDeferred", true);
            ++deferredAttachCount();
        }
        // a resizable editor fills a window that opened at the size kept for it; anything else takes its own size
        wrapped->attachEditor (editor, editorResizable && ! wrapped->hasLoadingSize());
        editorAttached();
        revealEditorWhenReady (hostComponent());
        OpenTrace::get().mark ("attached");
        OpenTrace::get().waitingForEditorPaint = ! OpenTrace::get().file.isEmpty();
    }
    bool isLoading() const noexcept { return loading; }
    // (tests: editors made after their frame opened)
    static int& loadedLaterCount() noexcept { static int n = 0; return n; }

    virtual ~EditorHost() override { stopHost(); }

    // round 190xd: whose view waits for its host's native window (a VST3 editor in this process)
    static bool attachDeferred (juce::AudioPluginInstance& p)
    {
        return p.getPluginDescription().pluginFormatName == "VST3" && sandboxedPluginProcessId (p) == 0 && ! isSandboxedPluginDead (p);
    }
    // (tests: editors whose attach waited / was made with the host's native window on the screen / without one)
    static int& deferredAttachCount() noexcept { static int n = 0; return n; }
    static int& revealedOnScreenCount() noexcept { static int n = 0; return n; }
    static int& revealedWithoutWindowCount() noexcept { static int n = 0; return n; }

    // Shows the waiting view once `hostWindow` has a native window that is on the screen: tried at the next message turn,
    // then every 25 ms for about a second. A host that never gets a native window never attaches the view (JUCE would
    // find no handle to attach to); a host that stays hidden (minimised) shows it after the second as before.
    // An editor shown without the wrapper is the window's content itself: setContentOwned / addAndMakeVisible made it
    // visible again; it waits hidden all the same (called right after the host adds its content)
    void keepViewWaiting()
    {
        if (auto* editor = shownEditor.getComponent(); editor != nullptr && (bool) editor->getProperties()["lynxAttachDeferred"])
            editor->setVisible (false);
    }

    void revealEditorWhenReady (juce::Component& hostWindow)
    {
        auto* editor = shownEditor.getComponent();
        if (editor == nullptr || ! (bool) editor->getProperties()["lynxAttachDeferred"])
            return;
        reveal ({ &hostWindow }, { editor }, { shownContent }, 0);
    }

private:
    static void reveal (juce::Component::SafePointer<juce::Component> host, juce::Component::SafePointer<juce::Component> editor,
                        juce::Component::SafePointer<juce::Component> wrapper, int attempt)
    {
        const auto again = [=] {
            if (attempt == 0)
                juce::MessageManager::callAsync ([=] { reveal (host, editor, wrapper, attempt + 1); });
            else
                juce::Timer::callAfterDelay (25, [=] { reveal (host, editor, wrapper, attempt + 1); });
        };
        if (attempt == 0)
            return again(); // (never inside the window's own setVisible: one message turn later at least)
        if (host == nullptr || editor == nullptr)
            return;
        auto* peer = host->getPeer();
        const auto onScreen = peer != nullptr && host->isShowing() && ! peer->isMinimised();
        if (! onScreen && attempt < 40)
            return again();
        if (peer == nullptr)
        {
            ++revealedWithoutWindowCount();
            crashguard::note ("plugin editor: no native window to attach the view to; left hidden (round 190xd)");
            return;
        }
        editor->getProperties().remove ("lynxAttachDeferred");
        ++revealedOnScreenCount();
        // the page the wrapper shows now decides (its Wrapper settings page or a crashed plugin's notice keep it hidden)
        const auto* wrapped = dynamic_cast<WrappedEditor*> (wrapper.getComponent());
        editor->setVisible (wrapped == nullptr || wrapped->showsEditor());
    }

public:

    virtual juce::Component& hostComponent() = 0;
    virtual bool hostActive() = 0;
    virtual void bringToFront() = 0;
    virtual bool hostMinimised() { return false; }
    // round 190ao: "Pin on top" (a detached window only)
    virtual bool pinnedOnTop() const { return false; }
    virtual void setPinnedOnTop (bool) {}
    virtual void addPinItem (juce::PopupMenu&) {}
    void* nativeHandle() { return hostComponent().getWindowHandle(); }

    juce::AudioPluginInstance* key() const noexcept { return &plugin; }

    static juce::AudioPluginInstance*& lastUsed()
    {
        static juce::AudioPluginInstance* last = nullptr;
        return last;
    }

    // True when nothing but this window keeps the plugin's adapter alive: the plugin was removed or replaced, its
    // channel deleted or the project closed (issue #9: the removed plugin's editor stayed on screen).
    bool orphaned() const noexcept { return owner != nullptr && owner.use_count() == 1; }

    // what reopening the editor elsewhere needs (issue #116: Detached closes it and opens it again, never re-parents it)
    std::shared_ptr<void> keepAlive() const { return owner; }
    const juce::String& hostTitle() const noexcept { return title; }
    // Round 190zs (issues #521 / #522): what the window's title bar says. A Mixer slot's plugin: "<plugin> - <insert>
    // (slot N)" as LYNX's own effect windows (its name as the slot shows it, so a renamed slot or insert follows within a
    // second); anything else: the title it was opened with. The format after the name ("ZL Equalizer 2 [VST3]") while the
    // LYNX extra "plugins.formatInTitle" is on (core/PluginTitle.h).
    juce::String composeTitle() const
    {
        const auto withFormat = plugintitle::showFormat;
        if (context.engine != nullptr && context.track >= 0 && context.slot >= 0)
        {
            const auto& mixer = context.engine->getSong().mixer;
            if (context.track < (int) mixer.size() && context.slot < (int) mixer[(std::size_t) context.track].effects.size())
            {
                auto name = quickpick::slotName (*context.engine, mixer[(std::size_t) context.track].effects[(std::size_t) context.slot]);
                if (name.isEmpty())
                    name = title.isNotEmpty() ? title : plugin.getName();
                const auto insertName = context.track == 0 ? tr ("Master") : lynx::utf8text::toJuce (mixer[(std::size_t) context.track].name);
                const auto where = insertName.isNotEmpty() ? insertName : tr ("Insert {0}", { juce::String (context.track) });
                return lynx::utf8text::toJuce (plugintitle::forSlot (name.toStdString(), formatTag.toStdString(), withFormat, where.toStdString(),
                                                                     tr ("slot {0}", { juce::String (context.slot + 1) }).toStdString()));
            }
        }
        const auto name = title.isNotEmpty() ? title : plugin.getName(); // (#521: never an empty title)
        return lynx::utf8text::toJuce (plugintitle::nameWithFormat (name.toStdString(), formatTag.toStdString(), withFormat));
    }
    const juce::String& shownTitle() const noexcept { return shown; }
    const PluginWindows::WrapperContext& getContext() const noexcept { return context; }

    // tests / shots: the periodic check now (the crash notice follows the plugin), and the window's content
    void pollNow() { timerCallback(); }
    // (round 190zy-C: a frame still loading makes its editor first: the tests and shots look at the editor)
    juce::Component* contentForShot()
    {
        finishLoading();
        return shownContent;
    }
    juce::Component* contentNow() const noexcept { return shownContent; }

    // Issue #495 (round 190xm): the first half of closing (destroyHost): the host leaves the screen and the editor is
    // deleted while the window and the plugin are still alive. On macOS the plugin's view first gives the window's first
    // responder back to the window's own view (platform/EditorClose.h: AppKit keeps it unretained, and the window's
    // teardown touched the freed view). Idempotent; the host's destructor does it when nobody did before.
    void closeEditor()
    {
        if (editorClosed)
            return;
        editorClosed = true;
        stopHost();
        if (auto* peer = hostComponent().getPeer())
            platform::releasePluginViewFocus (peer->getNativeHandle());
        shownEditor = nullptr;
        lv2View = nullptr;
        hideHost();
        removeEditor();
        shownContent = nullptr;
    }

    void addDetachedItem (juce::PopupMenu& menu)
    {
        auto* p = &plugin;
        const auto detached = opensDetached (plugin, context, title);
        menu.addItem (tr ("Detached"), true, detached, [p, detached] {
            juce::MessageManager::callAsync ([p, detached] { setDetachedAndReopen (*p, ! detached); });
        });
    }

    // FL's wrapper ▸ menu of a hosted plugin (round 190in, details190if R8: DF-120; FL manual Plugin wrapper › Plugin
    // Menu): FL's items in FL's order (ui/WrapperMenu.h), the Channel column for a channel's plugin
    void showWrapperMenu (juce::Component& anchor)
    {
        buildWrapperMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&anchor));
    }

    juce::PopupMenu buildWrapperMenu()
    {
        wrappermenu::Spec spec;
        auto* wrapped = dynamic_cast<WrappedEditor*> (shownContent);
        auto* engine = context.engine;
        const auto channelIndex = wrapped != nullptr && context.channel ? wrapped->channelIndex() : -1;
        if (engine != nullptr && channelIndex >= 0)
        {
            spec.channel = true;
            if (channelWrapperItemsHandler())
                channelWrapperItemsHandler() (channelIndex, spec);
            spec.routeToFreeMixerTrack = [engine, channelIndex] {
                engine->editSong ([channelIndex] (Song& s) {
                    if (channelIndex < (int) s.channels.size())
                        s.channels[(std::size_t) channelIndex].mixerTrack = s.claimFreeInsert();
                });
            };
        }
        if (wrapped != nullptr)
        {
            const juce::Component::SafePointer<WrappedEditor> safe (wrapped);
            spec.presets = [safe] (juce::PopupMenu& m) {
                if (safe != nullptr)
                    m = safe->presetBar().presetsMenu();
            };
            spec.savePresetAs = [safe] {
                if (safe != nullptr)
                    safe->presetBar().saveAs();
            };
            if (locateInBrowserHandler())
                spec.browsePresets = [folder = wrapped->presetBar().presetFolder()] {
                    folder.createDirectory();
                    if (locateInBrowserHandler())
                        locateInBrowserHandler() (folder);
                };
        }
        auto* p = &plugin;
        if (engine != nullptr)
        {
            // FL's "Add to plugin database (flag as favorite)": LYNX's favourites (the picker's stars)
            const auto id = plugin.getPluginDescription().createIdentifierString().toStdString();
            spec.addToDatabase = [engine, id] {
                auto& host = engine->getPluginHost();
                host.setFavourite (id, host.favourites().count (id) == 0);
            };
            spec.storeSpare = [p] { storeSpareState (*p); };
            if (hasSpareState (plugin))
                spec.flipSpare = [engine, p] { flipSpareState (*engine, *p); };
            const auto base = channelIndex >= 0 ? AutomationTarget { AutomationTargetKind::channelParam, channelIndex, 0, 0 }
                              : context.track >= 0 && context.slot >= 0 ? AutomationTarget { AutomationTargetKind::effectParam, context.track, context.slot, 0 }
                                                                        : AutomationTarget {};
            if (const auto targets = allPluginParameterTargets (plugin, base); ! targets.empty())
                spec.linkAll = [engine, targets] { openRemoteControlSettings (*engine, targets, false); };
            // round 190oa (DF-120, capture 190oa B4): Browse parameters = the Browser's Current project entry, open
            if (wrappermenu::browseParametersHandler() && (channelIndex >= 0 || (context.track >= 0 && context.slot >= 0)))
                spec.browseParameters = [channelIndex, t = context.track, sl = context.slot] {
                    if (wrappermenu::browseParametersHandler())
                        wrappermenu::browseParametersHandler() (channelIndex < 0, channelIndex >= 0 ? channelIndex : t, sl);
                };
            if (context.find)
                if (const auto* ref = context.find (const_cast<Song&> (engine->getSong())))
                {
                    spec.threaded = ref->threaded;
                    spec.toggleThreaded = [engine, find = context.find] {
                        engine->editSong ([find] (Song& song) {
                            if (auto* r = find (song))
                                r->threaded = ! r->threaded;
                        });
                    };
                }
            if (const auto& song = engine->getSong(); context.track >= 0 && context.track < (int) song.mixer.size() && context.slot >= 0
                                                      && context.slot < (int) song.mixer[(std::size_t) context.track].effects.size())
            {
                spec.smartDisable = song.mixer[(std::size_t) context.track].effects[(std::size_t) context.slot].smartDisable;
                spec.toggleSmartDisable = [engine, t = context.track, sl = context.slot] {
                    engine->editSong ([t, sl] (Song& song) {
                        if (t < (int) song.mixer.size() && sl < (int) song.mixer[(std::size_t) t].effects.size())
                            song.mixer[(std::size_t) t].effects[(std::size_t) sl].smartDisable = ! song.mixer[(std::size_t) t].effects[(std::size_t) sl].smartDisable;
                    });
                };
            }
        }
        // FL's "Make editor thumbnail": the Plugin picker's picture of this plugin, from its editor now
        spec.thumbnail = [editor = shownEditor, key = thumbKey] {
            if (editor != nullptr)
                pluginthumbs::captureEditor (key, *editor);
        };
        if (canDock (plugin))
        {
            const auto detached = opensDetached (plugin, context, title);
            spec.detached = detached;
            spec.toggleDetached = [p, detached] { juce::MessageManager::callAsync ([p, detached] { setDetachedAndReopen (*p, ! detached); }); };
        }
        else
            spec.detached = true;
        spec.extra = [this] (juce::PopupMenu& m) { addPinItem (m); };
        return wrappermenu::build (spec);
    }

protected:
    void startHost()
    {
        crashguard::note (("editor shown: " + plugin.getName()).toStdString()); // (its OpenGL / GPU setup runs when shown)
        plugin.addListener (this); // the editor's gestures: Last tweaked, automation recording (REA round 143)
        startTimerHz (10);         // its moves without gestures (round 162d)
        // round 190gq: while its editor is open, the plugin's channel / insert stays real-time (render-ahead): what the
        // editor shows and what a tweak does are heard at once
        if (context.engine != nullptr)
            context.engine->setEditorOpen (this, context.find, context.channel ? -1 : context.track, true);
    }

    void stopHost()
    {
        if (hostStopped) // (round 190xm: once; the step was noted twice, by the window and by the host)
            return;
        hostStopped = true;
        if (context.engine != nullptr)
            context.engine->setEditorOpen (this, {}, -1, false);
        editorlimit::forget (&plugin);
        crashguard::note (("closing the editor of " + plugin.getName()).toStdString());
        stopTimer();
        plugin.removeListener (this);
    }

    std::unique_ptr<juce::Component> content; // until the host takes it
    juce::Component* shownContent = nullptr;   // the host's content (owned by the host)

    // FL's Auto select linked modules [DECOMP FUN_00f5c5f0 -> FUN_00f5c340] (round 187a): called when the host
    // (floating window or docked frame) becomes the one in use
    void focusLinked()
    {
        if (auto* wrapped = dynamic_cast<WrappedEditor*> (shownContent))
        {
            const auto [channel, insert] = wrapped->linked();
            markLinkedWindow (hostComponent(), channel, insert);
            linkedWindowFocused (hostComponent());
        }
    }
    // closeEditor's two steps (issue #495): the host off the screen, then the editor (the content) deleted
    virtual void hideHost() = 0;
    virtual void removeEditor() = 0;
    // round 190zs (#521 / #522): the window shows a new title (the slot or insert renamed, the format switch moved)
    virtual void retitle (const juce::String& newTitle, bool again) = 0;
    // round 190zy-C: the editor was made into the open frame (finishLoading): what the host does with it then
    virtual void editorAttached() {}
    bool loading = false; // (round 190zy-C: the frame shows "Loading <plugin>..." until finishLoading)
    juce::String formatTag; // "VST3", "VST2 32-bit"... (empty: none to show)
    juce::String shown;     // the title shown now (composeTitle)
    bool editorResizable = false;
    bool keysFromPluginView = false; // issue #96: the editor's unused keys come back (listenForKeysPluginLeaves)
    bool editorClosed = false, hostStopped = false;

private:
    // round 162d (issue #8): many plugins move their parameters without begin/end gestures, so their knobs never
    // became "Last tweaked". A change made on the UI thread while this window is active or under the mouse, when it
    // is the only parameter that moved since the last tick, counts as a tweak (core/LastTweaked.h; automation and
    // links run on the audio thread, preset loads move many parameters at once).
    void audioProcessorParameterChanged (juce::AudioProcessor*, int index, float) override
    {
        if (juce::MessageManager::getInstanceWithoutCreating() != nullptr && juce::MessageManager::getInstance()->isThisTheMessageThread())
            changes.changed (index);
    }
    void timerCallback() override
    {
        auto& host = hostComponent();
        // the Plugin picker's picture of this plugin (round 171c): its editor once it has been drawn for a while
        if (++ticks == 15 && shownEditor != nullptr && shownEditor->isShowing() && ! hostMinimised())
            pluginthumbs::captureEditor (thumbKey, *shownEditor);
        // round 190zs (#521): the title follows the slot's and the insert's names and the format switch (once a second);
        // and it is written once more 0.3 s and 2 s after the window opened, so a window manager that read the window's
        // title before it was there (an empty title bar until the window was used again) gets it
        if (ticks % 10 == 5)
            if (auto now = composeTitle(); now != shown)
            {
                shown = now;
                retitle (shown, false);
                setSandboxedEditorTitle (plugin, shown);
            }
        if (ticks == 3 || ticks == 20)
            retitle (shown, true);
        const auto mouse = juce::Desktop::getInstance().getMainMouseSource().getScreenPosition().roundToInt();
        const auto active = hostActive() || (host.isShowing() && host.getScreenBounds().contains (mouse));
        if (auto* wrapped = dynamic_cast<WrappedEditor*> (shownContent))
        {
            wrapped->refreshSidechain();
            wrapped->refreshKeyboardPriority(); // (undo, a project loaded)
            // round 190ao: the plugin went down while its window is open: the notice with "Reload" (only on request)
            if (context.reload && ! wrapped->isDown() && (isSandboxedPluginDead (plugin) || (context.down && context.down())))
            {
                // round 190gg (B1): a plugin that crashed inside LYNX may run in a process of its own from now on
                std::function<void()> separate;
                juce::String name;
                if (const auto* ref = context.engine != nullptr && context.find ? context.find (const_cast<Song&> (context.engine->getSong())) : nullptr)
                    name = lynx::utf8text::toJuce (ref->name);
                if (! isSandboxedPlugin (plugin) && ! isBridged32 (plugin) && PluginWindows::canAlwaysRunSeparately (name))
                    separate = [engine = context.engine, name] {
                        juce::MessageManager::callAsync ([engine, name] { PluginWindows::alwaysRunSeparately (*engine, name); });
                    };
                wrapped->setDown (true, [reload = context.reload] { juce::MessageManager::callAsync (reload); }, std::move (separate), name);
            }
        }
        if (const auto moved = changes.tick (active); moved >= 0 && PluginWindows::onGesture)
        {
            PluginWindows::onGesture (plugin, moved, true);
            PluginWindows::onGesture (plugin, moved, false);
            if (PluginWindows::onEditorEdit) // (round 191c: a move without a gesture joins the undo step of the moves after it)
            {
                PluginWindows::onEditorEdit (plugin, true, false);
                PluginWindows::onEditorEdit (plugin, false, false);
            }
        }
    }
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int index) override { gesture (index, true); }
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int index) override { gesture (index, false); }
    void gesture (int index, bool starting)
    {
        auto* p = &plugin;
        if (juce::MessageManager::getInstanceWithoutCreating() != nullptr && juce::MessageManager::getInstance()->isThisTheMessageThread())
        {
            changes.gesture (index, starting);
            // (round 191c: the undo step's state before the gesture is taken now, before the plugin moves anything)
            if (PluginWindows::onEditorEdit)
                PluginWindows::onEditorEdit (*p, starting, true);
        }
        else
            juce::MessageManager::callAsync ([p, starting] {
                if (PluginWindows::onEditorEdit)
                    PluginWindows::onEditorEdit (*p, starting, true);
            });
        juce::MessageManager::callAsync ([p, index, starting] {
            if (PluginWindows::onGesture)
                PluginWindows::onGesture (*p, index, starting);
        });
    }

    juce::AudioPluginInstance& plugin;
    juce::String title;
    PluginWindows::WrapperContext context;
    lasttweak::ChangeFilter changes;
    juce::Component::SafePointer<juce::Component> shownEditor;
    std::unique_ptr<Lv2ViewShown> lv2View; // (round 192a, #567)
    void watchLv2View (juce::Component& editor)
    {
        if (plugin.getPluginDescription().pluginFormatName == "LV2")
            lv2View = std::make_unique<Lv2ViewShown> (editor);
    }
    std::string thumbKey;
    int ticks = 0;
};

void closeHostOf (const juce::AudioPluginInstance* plugin);
void pinnedWindowsChanged();

// round 190oa (DF-130): the key a plugin's window keeps its place under (ui/WindowPlaces.h): a mixer slot's by its place,
// a channel's by the channel; empty: none
juce::String placeKeyFor (const PluginWindows::WrapperContext& context)
{
    if (context.track >= 0 && context.slot >= 0)
        return windowplaces::slotKey (context.track, context.slot);
    if (context.channel && context.engine != nullptr && context.find)
    {
        auto& song = const_cast<Song&> (context.engine->getSong());
        if (const auto* channelRef = context.find (song))
            for (int c = 0; c < (int) song.channels.size(); ++c)
                if (&song.channels[(std::size_t) c].plugin == channelRef)
                    return windowplaces::channelKey (song.channels[(std::size_t) c].uid, c);
    }
    return {};
}

// FL's "Detached": the editor in a top-level window of its own, kept above the main window (LYNX's only kind so far).
class PluginWindow final : public juce::DocumentWindow, public EditorHost
{
public:
    PluginWindow (std::shared_ptr<void> keepAlive, juce::AudioPluginInstance& p, const juce::String& title, PluginWindows::WrapperContext context,
                  bool deferEditor = false)
        : DocumentWindow (title, theme::colour::bg1, DocumentWindow::closeButton | DocumentWindow::minimiseButton, windowhints::addToDesktopNow),
          EditorHost (std::move (keepAlive), p, title, std::move (context), deferEditor)
    {
        setName (shownTitle()); // (round 190zs, #521 / #522: composed by the host; set before the window is on the desktop)
        setUsingNativeTitleBar (true);
        useClassicRendering();
        if (keysFromPluginView)
            getProperties().set ("lynxPluginWindow", true);
        shownContent = content.get();
        setContentOwned (content.release(), true);
        keepViewWaiting(); // (round 190xd)
        setResizable (editorResizable, false);
        centreWithSize (getWidth(), getHeight());
        windowhints::show (*this, placeKeyFor (getContext())); // (round 190xm, issue #487: placed and sized before it is shown)
        windowhints::setTitle (*this, getName(), true); // (round 190zs, #521: EWMH's _NET_WM_NAME too, from the start)
        revealEditorWhenReady (*this); // (round 190xd: the VST3 view attaches once this window is on the screen)
        if (isLoading())
            getProperties().set ("lynxIconLater", true); // (round 190zy-C: its icon after the loading frame: finishLoading)
        keepAboveMainWindow (*this);
        startHost();
        // round 190ao: LYNX's "Pin on top", remembered with the plugin in the project
        if (auto* wrapped = dynamic_cast<WrappedEditor*> (shownContent))
        {
            wrapped->mayTakeSize = [this] (int, int) { return ! windowhints::fillsItsScreen (*this); }; // (round 192a)
            wrapped->setPin ([this] (bool on) { setPinned (on, true); }, pinnable());
            // round 191u (d2): "Dock back" when this plugin can dock (not in a separate process, docking on, a DPI-aware editor)
            if (discover::popOutButton && canDock (p) && ! dpiUnawareEditor (p, getContext()))
                wrapped->setDockBack ([pp = &p] { juce::MessageManager::callAsync ([pp] { setDetachedAndReopen (*pp, false); }); });
            const auto& c = getContext();
            const auto* ref = c.engine != nullptr && c.find ? c.find (const_cast<Song&> (c.engine->getSong())) : nullptr;
            if (ref != nullptr && ref->pinned && pinnable())
                setPinned (true, false);
        }
        // round 190zy-C (owner decision L4 A): opened loading, the editor is made a message turn after the "Loading" body
        // was first painted (on the screen by then), or after half a second when no paint came (a window kept hidden)
        if (auto* wrapped = dynamic_cast<WrappedEditor*> (shownContent); wrapped != nullptr && isLoading())
        {
            const juce::Component::SafePointer<PluginWindow> safe (this);
            wrapped->onLoadingPainted = [safe] {
                if (safe != nullptr)
                    safe->finishLoading();
            };
            juce::Timer::callAfterDelay (500, [safe] {
                if (safe != nullptr)
                    safe->finishLoading();
            });
        }
    }

    void editorAttached() override
    {
        setResizable (editorResizable, false);
        windowhints::resizableChanged (*this); // (round 192a: it opened with "Loading <plugin>...", which has one size)
        keepViewWaiting(); // (round 190xd)
    }

    // A plugin in a separate process shows its editor in a window of that process: LYNX can't keep that one in front.
    bool pinnable() const { return ! isSandboxedPlugin (*key()); }
    // (round 190oh: FL's "DPI aware" off. The first native window is made inside PluginWindows::open's DPI-unaware
    // scope; this keeps a native window made again later unaware too)
    const bool dpiUnaware = dpiUnawareEditor (*key(), getContext());
    bool pinnedOnTop() const override { return pinned; }
    void setPinnedOnTop (bool on) override { setPinned (on, true); }

    void setPinned (bool on, bool save)
    {
        pinned = on && pinnable();
        if (auto* wrapped = dynamic_cast<WrappedEditor*> (shownContent))
            wrapped->showPinned (pinned);
        if (const auto& c = getContext(); save && c.engine != nullptr && c.find)
        {
            c.engine->editSong ([find = c.find, on = pinned] (Song& song) {
                if (auto* ref = find (song))
                    ref->pinned = on;
            }, false);
            c.engine->markModified();
        }
       #if JUCE_LINUX || JUCE_BSD
        // X11 has no owner windows and JUCE can only raise a window there by activating it, which would take the
        // keyboard from the window being used: the window manager's "always on top" instead
        setAlwaysOnTop (pinned);
       #else
        pinnedWindowsChanged();
       #endif
    }

    void addPinItem (juce::PopupMenu& menu) override
    {
        menu.addItem (tr ("Always on top"), pinnable(), pinned, [safe = juce::Component::SafePointer<PluginWindow> (this)] {
            if (safe != nullptr)
                safe->setPinned (! safe->pinned, true);
        });
    }

    // round 157a: the window that holds a third-party editor draws LYNX's few pixels with GDI, not Direct2D (JUCE 8's
    // default). A plugin's OpenGL child window then sits in a classic redirected top-level window, as in every other
    // host — a Direct2D / DXGI swap-chain parent is where Intel's OpenGL driver crashed in SetPixelFormat (her
    // Auto-Tune Pro editor, 2026-10-25). (Re-applied whenever the native window is re-created.)
    void addToDesktop (int styleFlags, void* nativeWindowToAttachTo) override
    {
        // (round 190oh: a DPI-unaware editor's window stays DPI-unaware when its native window is made again)
        std::optional<juce::ScopedDPIAwarenessDisabler> dpi;
        if (dpiUnaware)
            dpi.emplace();
        DocumentWindow::addToDesktop (styleFlags, nativeWindowToAttachTo);
        useClassicRendering();
    }

    void useClassicRendering()
    {
        getProperties().set ("lynxGdi", true);
       #if JUCE_WINDOWS
        if (auto* peer = getPeer())
            if (const auto engines = peer->getAvailableRenderingEngines(); engines.size() > 1 && peer->getCurrentRenderingEngine() != 0)
                peer->setCurrentRenderingEngine (0); // "Software Renderer" (GDI)
       #endif
    }

    ~PluginWindow() override
    {
        closeEditor(); // (done before by destroyHost: issue #495)
    }

    void hideHost() override
    {
        // round 165q: closing the active plugin window (its X, F12, Alt+F12, removing the plugin) let Windows hand the
        // activation to another program (seen: a terminal on the second screen) instead of LYNX, so Space and the
        // shortcuts went there. The main window takes it first, while LYNX is still the foreground program.
        if (isActiveWindow())
            activateMainWindow();
        setVisible (false);
    }

    // the UI must be destroyed before the plugin (which may die together with the host's keep-alive)
    void removeEditor() override { clearContentComponent(); }

    void closeButtonPressed() override { closeHostOf (key()); }

    void retitle (const juce::String& newTitle, bool again) override { windowhints::setTitle (*this, newTitle, again); }

    juce::Component& hostComponent() override { return *this; }
    bool hostActive() override { return isActiveWindow(); }
    bool hostMinimised() override { return isMinimised(); }
    void bringToFront() override { toFront (true); }

    void activeWindowStatusChanged() override
    {
        DocumentWindow::activeWindowStatusChanged();
        if (isActiveWindow())
        {
            lastUsed() = key();
            editorlimit::touch (key()); // (round 189o: the limit closes the least recently used editors)
            focusLinked();
        }
    }

private:
    bool pinned = false;
};

// The gear that shows/hides a docked plugin window's own header strip (the tabs, ▸ menu, presets and so on).
// Same drawing as the channel settings window's: a Path gear.
class HeaderToggle final : public juce::Button
{
public:
    HeaderToggle() : juce::Button ("headerToggle")
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
        setClickingTogglesState (true);
        setTooltip (tr ("Show / hide the header"));
    }

    void paintButton (juce::Graphics& g, bool over, bool /*down*/) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();

        const float side = juce::jmin (bounds.getWidth(), bounds.getHeight());

        if (side <= 0.0f)
            return;

        // Gear dimensions are relative to the button size.
        const float outerRadius = side * 0.38f;
        const float rootRadius  = outerRadius * 0.68f;
        const float flankRadius = outerRadius * 0.88f;
        const float holeRadius  = outerRadius * 0.34f;

        constexpr int numTeeth = 6;
        constexpr int pointsPerTooth = 8;

        // Mechanical gear profile.
        // Flat tooth tips replace the rounded petal-like teeth.
        constexpr float toothAngles[] =
        {
            -26.0f, -20.0f, -15.0f, -12.0f,
            12.0f, 15.0f, 20.0f, 26.0f
        };

        const float radii[pointsPerTooth] =
        {
            rootRadius, rootRadius,
            flankRadius, outerRadius,
            outerRadius, flankRadius,
            rootRadius, rootRadius
        };

        juce::Array<juce::Point<float>> points;
        points.ensureStorageAllocated (numTeeth * pointsPerTooth);

        // Construct the six-tooth gear
        for (int tooth = 0; tooth < numTeeth; tooth++)
        {
            const float toothRotation = juce::MathConstants<float>::twoPi * static_cast<float> (tooth) / static_cast<float> (numTeeth);
            
            for (int i = 0; i < pointsPerTooth; i++)
            {
                const float angle = toothRotation + toothAngles[i] * juce::MathConstants<float>::pi / 180.f - juce::MathConstants<float>::halfPi;

                const float radius = radii[i];

                points.add ({ cx + std::cos (angle) * radius, cy + std::sin (angle) * radius });
            }
            
        }

        // Small corner rounding for a clean, modern appearance.
        const float cornerRadius = outerRadius * 0.045f;

        auto pointOnEdge = [] (juce::Point<float> from, juce::Point<float> to, float distance)
        {
            const float length = from.getDistanceFrom (to);

            if (length <= 0.0001f)
                return from;

            return from + (to - from) * (distance / length);
        };

        juce::Path gear;

        const int pointCount = points.size();

        for (int i = 0; i < pointCount; i++)
        {
            const auto current = points[i];
            const auto previous = points[(i + pointCount - 1) % pointCount];
            const auto next = points[(i + 1) % pointCount];
            const auto entry = pointOnEdge (current, previous, cornerRadius);
            const auto exit = pointOnEdge (current, next, cornerRadius);

            if (i == 0)
                gear.startNewSubPath (entry);
            else
                gear.lineTo (entry);

            gear.quadraticTo (current, exit);
        }
        
        gear.closeSubPath();

        // Create the circular centre hole.
        juce::Path hole;

        hole.addEllipse (-holeRadius, -holeRadius, holeRadius * 2.0f, holeRadius * 2.0f);

        // Reverse winding so the circle is subtracted from the gear.
        hole.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f).translated (cx, cy));
        
        gear.addPath (hole);

        // Preserve LYNX's existing toggle and hover colours.
        g.setColour (getToggleState() || over ? theme::colour::accent : theme::colour::textSecondary);
        g.fillPath (gear);
    }
};

// FL's docked plugin window (issue #116): the editor in a frame that floats in the desktop, a native child window of the
// main window, so a clicked panel (also a native child) comes in front of it. FL's title strip: the plugin menu at the
// left (its last item "Detached"), the title, minimise and close at the right.
class DockedPluginFrame final : public juce::Component, public EditorHost, public DockedSizing
{
public:
    DockedPluginFrame (std::shared_ptr<void> keepAlive, juce::AudioPluginInstance& p, const juce::String& title, PluginWindows::WrapperContext context,
                       Workspace& w)
        : EditorHost (std::move (keepAlive), p, title, std::move (context)),
          workspace (w)
    {
        setName (shownTitle()); // (round 190zs, #521 / #522)
        setOpaque (true);
        setWantsKeyboardFocus (true);
        for (auto* b : { &minimiseButton, &closeButton })
        {
            b->setFlat (true);
            b->setIconSizing (0.62f, 14.0f);
            b->setWantsKeyboardFocus (false);
            b->setMouseClickGrabsKeyboardFocus (false);
            addAndMakeVisible (b);
        }
        // FL's ▸ wrapper menu at the title's left (round 190in, R8)
        addAndMakeVisible (menuButton);
        menuButton.onClick = [this] { showWrapperMenu (menuButton); };
        minimiseButton.setTooltip (tr ("Minimize"));
        minimiseButton.onClick = [this] { setMinimisedFrame (! minimised); };
        closeButton.setTooltip (tr ("Close"));
        closeButton.onClick = [this] { closeHostOf (key()); };
        // round 191u (item d2, LYNX extra "plugins.popOutButton"): one click detaches the window (FL's ▸ menu › Detached)
        popOutButton.setComponentID ("plugin.popOut");
        popOutButton.setFlat (true);
        popOutButton.setIconSizing (0.62f, 14.0f);
        popOutButton.setWantsKeyboardFocus (false);
        popOutButton.setMouseClickGrabsKeyboardFocus (false);
        popOutButton.setTooltip (tr ("Detach: move this window anywhere, even outside LYNX"));
        popOutButton.onClick = [p = key()] { juce::MessageManager::callAsync ([p] { setDetachedAndReopen (*p, true); }); };
        addChildComponent (popOutButton);
        popOutButton.setVisible (discover::popOutButton);

        shownContent = content.get();
        addAndMakeVisible (*content);
        keepViewWaiting(); // (round 190xd)
        content->addMouseListener (this, true); // a click anywhere in it brings the frame in front
        // round 190in (design190ia FW-5): FL's title strip holds the preset ◀ name ▶ (the strip under it gives them up)
        addAndMakeVisible (headerToggle);
        // the gear (PR #256): the header shows until it hides it (lit while hidden); rememberHeader gives the window its key
        headerToggle.onClick = [this] {
            if (auto* wrapped = dynamic_cast<WrappedEditor*> (shownContent))
                wrapped->setHeaderCollapsed (headerToggle.getToggleState());
            windowplaces::setHeaderHidden (headerMemory, headerToggle.getToggleState());
        };
        if (auto* wrapped = dynamic_cast<WrappedEditor*> (content.get()))
        {
            wrapped->mayTakeSize = [this] (int w, int h) { return ! minimised && roomInWorkspace (w, h + titleHeight); }; // (round 192a)
            wrapped->movePresetsTo (*this);
            titlePresets = &wrapped->presetComponent();
        }
        if (editorResizable)
        {
            corner = std::make_unique<juce::ResizableCornerComponent> (this, &limits);
            limits.setMinimumSize (200, titleHeight + 60);
            addAndMakeVisible (*corner);
        }
        const auto size = juce::Rectangle<int> (content->getWidth(), content->getHeight() + titleHeight);
        setBounds (workspace.placeForDockedFrame (size.getWidth(), size.getHeight()));
        // (round 192e: laid out here in any case. An editor narrower than the strip was with the presets in it had the frame at
        // its size already while they moved, so nothing placed them in the title: they stayed a line too low, as in
        // 0.1.35.1's captures at 125 and 150 %)
        resized();

        workspace.addDockedFrame (*this);
        if (! nativechild::attach (*this, workspace))
            workspace.addAndMakeVisible (*this); // (no native window: a plain child of the desktop)
        fitDockedWindow (*this); // (round 191t: a resizable editor larger than the desktop shrinks to it; the strip stays inside)
        forwardUnusedPluginKeys (*this); // (round 190ra: what the plugin leaves plays the typing keyboard, as detached; first)
        nativechild::forwardUnusedKeys (*this);
        // round 190ev (issue #152): a click in the plugin's own view (its native window, which JUCE never hears of)
        // brings the frame in front too, as a click on the frame does
        nativechild::raiseOnAnyClick (*this, [this] {
            lastUsed() = key();
            editorlimit::touch (key());
            focusLinked();
        });
        getProperties().set ("lynxPluginWindow", true);
        useClassicRendering();
        setVisible (true);
        toFront (false);
        noteEditorRaised (*this); // (issue #191: opened by a press in a panel, it stays in front of that panel)
        nativechild::raiseOverlays();
        revealEditorWhenReady (*this); // (round 190xd: the VST3 view attaches once the frame's native window is on the screen)
        startHost();
    }

    ~DockedPluginFrame() override
    {
        closeEditor(); // (done before by destroyHost: issue #495)
        workspace.removeDockedFrame (*this);
        corner = nullptr;
        // the native window before the frame
        nativechild::detach (*this);
        if (auto* parent = getParentComponent())
            parent->removeChildComponent (this);
    }

    juce::Component& hostComponent() override { return *this; }
    bool hostMinimised() override { return minimised; }

    void hideHost() override { setVisible (false); }
    void retitle (const juce::String& newTitle, bool) override // (round 190zs: drawn in its own title strip)
    {
        setName (newTitle);
        repaint (getLocalBounds().removeFromTop (titleHeight));
    }

    // the UI goes before the plugin (which may die together with the host's keep-alive)
    void removeEditor() override
    {
        if (content != nullptr)
            content->removeMouseListener (this);
        titlePresets = nullptr; // (the wrapper's)
        removeChildComponent (content.get());
        content = nullptr;
    }

    bool hostActive() override
    {
        if (hasKeyboardFocus (true))
            return true;
       #if JUCE_WINDOWS
        if (auto* own = static_cast<HWND> (getWindowHandle()))
            if (const auto focus = GetFocus(); focus != nullptr && (focus == own || IsChild (own, focus)))
                return true;
       #endif
        return false;
    }

    void bringToFront() override
    {
        if (minimised)
            setMinimisedFrame (false);
        // round 190xt (190xk finding: "Open Melodyne editor" on an open editor did not bring it back): a hidden frame shows
        // again, and it comes in front of the panels the way a click on it does (a native child: toFront asks the system)
        if (! isVisible())
            setVisible (true);
        toFront (true);
        if (nativechild::isAttached (*this))
            toFront (false);
        noteEditorRaised (*this); // (issue #191)
        nativechild::raiseOverlays();
        lastUsed() = key();
        editorlimit::touch (key()); // (round 189o: the limit closes the least recently used editors)
        focusLinked();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        // round 190xt (190xk finding: Ctrl+Z did not reach the docked Melodyne view after a click on the header): a press on
        // the frame itself (its title strip) gives it the keyboard focus, as FL's plugin windows take it when activated;
        // presses inside the editor keep the editor's own focus handling
        toFront (e.eventComponent == this);
        if (e.eventComponent == this && e.y < titleHeight && ! e.mods.isPopupMenu() && nativechild::isAttached (*this))
            focusPluginViewIn (*this); // (its own native window: only its own plugin's views are inside)
        nativechild::raiseOverlays();
        lastUsed() = key();
        editorlimit::touch (key()); // (round 189o: the limit closes the least recently used editors)
        focusLinked();
        if (e.eventComponent != this)
            return;
        if (e.mods.isPopupMenu() && e.y < titleHeight)
        {
            // FL: a right-click on a channel window's title renames the channel (DF-119); else the wrapper menu
            wrappermenu::Spec spec;
            if (auto* wrapped = dynamic_cast<WrappedEditor*> (shownContent); wrapped != nullptr && getContext().channel && wrapped->channelIndex() >= 0
                                                                            && channelWrapperItemsHandler())
                channelWrapperItemsHandler() (wrapped->channelIndex(), spec);
            if (spec.rename != nullptr)
                spec.rename();
            else
                showWrapperMenu (menuButton);
            return;
        }
        dragging = e.y < titleHeight;
        dragStart = nativechild::boundsIn (*this, workspace);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging || e.eventComponent != this)
            return;
        const auto delta = e.getScreenPosition() - e.getMouseDownScreenPosition();
        auto r = dragStart.translated (delta.x, delta.y);
        // the title strip stays reachable inside the desktop
        const auto area = workspace.getLocalBounds();
        r.setX (juce::jlimit (-r.getWidth() + 80, juce::jmax (0, area.getWidth() - 80), r.getX()));
        r.setY (juce::jlimit (0, juce::jmax (0, area.getHeight() - titleHeight), r.getY()));
        nativechild::place (*this, workspace, r);
    }

    void mouseUp (const juce::MouseEvent&) override { dragging = false; }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.eventComponent == this && e.y < titleHeight)
            setMinimisedFrame (! minimised);
    }

    bool keyPressed (const juce::KeyPress& press) override
    {
        if (press == juce::KeyPress::escapeKey && escclose::enabled()) // FL closes the focused plugin window with Esc (round 170h; #217's switch)
        {
            juce::MessageManager::callAsync ([k = key()] { closeHostOf (k); });
            return true;
        }
        return false;
    }

    void paint (juce::Graphics& g) override
    {
        using namespace theme;
        g.fillAll (colour::bg1);
        auto strip = getLocalBounds().removeFromTop (titleHeight);
        // round 191m (issue #422, OCTAV3R's "4": the title strip as the Mixer's bar, one tone for instruments and another
        // for effects; the LYNX extra "Each area keeps a tone of its own" off: bg3 as before; Settings › Theme's area dots)
        g.setColour (colour::areas::pluginTitle (getContext().channel));
        g.fillRect (strip);
        g.setColour (colour::border);
        g.fillRect (strip.removeFromBottom (1));
        auto text = getLocalBounds().removeFromTop (titleHeight).withTrimmedLeft (headerToggle.getRight() + 8).withTrimmedRight (2 * titleHeight + 6);
        if (popOutButton.isVisible()) // (round 191u, d2)
            text.setRight (juce::jmin (text.getRight(), popOutButton.getX() - 4));
        if (titlePresets != nullptr && titlePresets->getParentComponent() == this)
            text.setRight (titlePresets->getX() - 6);
        // FL's two tones (round 190in, FW-5): "Name" bright, " (target)" dim
        const auto title = getName(); // (round 190zs: the composed title, #521 / #522)
        const auto open = title.lastIndexOf (" (");
        const auto head = open > 0 && title.endsWithChar (')') ? title.substring (0, open) : title;
        g.setColour (colour::textPrimary);
        g.setFont (font (type::body, true));
        const auto headW = juce::jmin (text.getWidth(), juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), head) + 1);
        g.drawFittedText (head, text.withWidth (headW), juce::Justification::centredLeft, 1, 1.0f);
        if (head.length() < title.length())
        {
            g.setColour (colour::textSecondary);
            g.setFont (font (type::body));
            g.drawText (title.substring (open), text.withTrimmedLeft (headW), juce::Justification::centredLeft, true);
        }
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        g.setColour (theme::colour::borderStrong);
        g.drawRect (getLocalBounds(), 1);
    }

    void resized() override
    {
        auto strip = getLocalBounds().removeFromTop (titleHeight).reduced (3, 2);
        const auto left = strip.getX();
        menuButton.setBounds (left, 0, 18, titleHeight);
        headerToggle.setBounds (left + 22, 0, 18, titleHeight);
        strip.removeFromLeft (22 + 18);
        closeButton.setBounds (strip.removeFromRight (strip.getHeight()));
        strip.removeFromRight (2);
        minimiseButton.setBounds (strip.removeFromRight (strip.getHeight()));
        if (popOutButton.isVisible())
        {
            strip.removeFromRight (2);
            popOutButton.setBounds (strip.removeFromRight (strip.getHeight()));
        }
        if (titlePresets != nullptr && titlePresets->getParentComponent() == this)
        {
            strip.removeFromRight (6);
            titlePresets->setBounds (strip.removeFromRight (juce::jmin (190, juce::jmax (0, strip.getWidth() / 2))));
        }
        if (shownContent != nullptr && ! minimised)
        {
            const juce::ScopedValueSetter<bool> guard (laying, true);
            if (editorResizable)
                shownContent->setBounds (getLocalBounds().withTrimmedTop (titleHeight));
            else
                shownContent->setTopLeftPosition (0, titleHeight);
        }
        if (corner != nullptr)
            corner->setBounds (getWidth() - 14, getHeight() - 14, 14, 14);
    }

    // the editor resized itself (or its wrapper switched pages): the frame follows
    void childBoundsChanged (juce::Component* child) override
    {
        if (child == shownContent && ! laying && ! minimised)
        {
            setSize (child->getWidth(), child->getHeight() + titleHeight);
            if (auto* wrapped = dynamic_cast<WrappedEditor*> (child); wrapped != nullptr && wrapped->isFollowingLimits())
                return; // (round 192a: roomInWorkspace has said yes; the frame stays where it is)
            // round 191t: past the desktop, it fits again (a resizable editor is asked once per size it grew to: one that
            // refuses keeps its size, placed with its strip inside)
            if (const auto grown = getBounds(); grown.getWidth() != fittedFrom.x || grown.getHeight() != fittedFrom.y)
            {
                fittedFrom = { grown.getWidth(), grown.getHeight() };
                fitDockedWindow (*this);
            }
            else
            {
                const juce::ScopedValueSetter<juce::Component*> keep (shownContent, nullptr); // (place only: no size asked again)
                fitDockedWindow (*this);
            }
        }
    }

    juce::Rectangle<int> presetsAtForCheck() const { return titlePresets != nullptr ? titlePresets->getBounds() : juce::Rectangle<int>(); }
    // (round 192e, for the check) where the presets are when they are in the title strip, left of its buttons; else empty
    juce::Rectangle<int> presetsInStripForCheck() const
    {
        if (titlePresets == nullptr || titlePresets->getParentComponent() != this)
            return {};
        const auto at = titlePresets->getBounds();
        const auto end = popOutButton.isVisible() ? popOutButton.getX() : minimiseButton.getX();
        return at.getY() >= 0 && at.getBottom() <= titleHeight && at.getRight() <= end && at.getX() >= headerToggle.getRight() ? at : juce::Rectangle<int>();
    }

    // round 191t (ui/WindowOwner.h): a resizable editor's frame shrinks to the desktop down to the frame's own limits
    juce::ComponentBoundsConstrainer* dockedLimits() override { return editorResizable && shownContent != nullptr ? &limits : nullptr; }

    // rollup 0.1.31 step 7: the window's key for its header choice (the gear, PR #256); a hidden one is hidden again
    void rememberHeader (const juce::String& key)
    {
        headerMemory = key;
        const auto hidden = windowplaces::headerHidden (key);
        headerToggle.setToggleState (hidden, juce::dontSendNotification);
        if (auto* wrapped = dynamic_cast<WrappedEditor*> (shownContent))
            wrapped->setHeaderCollapsed (hidden);
    }

private:
    static constexpr int titleHeight = 24;

    // round 192a: a frame that grows to this size where it is stays inside the workspace
    bool roomInWorkspace (int w, int h)
    {
        const auto* area = editorDockArea() != nullptr ? editorDockArea() : &workspace;
        const auto now = nativechild::boundsIn (*this, *area);
        return (w <= now.getWidth() || now.getX() + w <= area->getWidth()) && (h <= now.getHeight() || now.getY() + h <= area->getHeight());
    }

    // FL's minimise of a docked window: only the title strip stays
    void setMinimisedFrame (bool shouldBe)
    {
        if (minimised == shouldBe || shownContent == nullptr)
            return;
        minimised = shouldBe;
        shownContent->setVisible (! minimised);
        if (corner != nullptr)
            corner->setVisible (! minimised);
        if (minimised)
        {
            restoredHeight = getHeight();
            // a plugin's native view isn't always unmapped with its component (issue #8): out of the frame, it is clipped
            shownContent->setTopLeftPosition (-12000, -12000);
            setSize (juce::jmin (getWidth(), 320), titleHeight);
        }
        else
        {
            setSize (shownContent->getWidth(), restoredHeight);
            resized();
        }
    }

    void useClassicRendering()
    {
       #if JUCE_WINDOWS
        if (auto* peer = getPeer()) // (as PluginWindow: GDI around a third-party editor)
            if (const auto engines = peer->getAvailableRenderingEngines(); engines.size() > 1 && peer->getCurrentRenderingEngine() != 0)
                peer->setCurrentRenderingEngine (0);
       #endif
    }

    Workspace& workspace;
    wrappermenu::MenuArrow menuButton;
    HeaderToggle headerToggle;
    juce::String headerMemory; // (rollup 0.1.31 step 7: its key in windowplaces' hidden headers; empty: not remembered)
    IconButton minimiseButton { "minimise", Icon::minimise }, closeButton { "close", Icon::close };
    IconButton popOutButton { "popOut", Icon::detach }; // (round 191u, d2)
    juce::Component* titlePresets = nullptr; // the wrapper's preset bar, in the title strip (owned by the wrapper)
    juce::ComponentBoundsConstrainer limits;
    std::unique_ptr<juce::ResizableCornerComponent> corner;
    juce::Rectangle<int> dragStart;
    bool dragging = false, minimised = false, laying = false;
    int restoredHeight = 0;
    juce::Point<int> fittedFrom; // (round 191t: the size the editor grew to that was last fitted)
};

} // namespace

std::function<void (const juce::AudioPluginInstance&, int, bool)> PluginWindows::onGesture;
std::function<void (const juce::AudioPluginInstance&, bool, bool)> PluginWindows::onEditorEdit;

namespace
{
std::map<juce::AudioPluginInstance*, std::unique_ptr<EditorHost>>& windows()
{
    static std::map<juce::AudioPluginInstance*, std::unique_ptr<EditorHost>> open;
    return open;
}

// Round 190rp (crash reports since 0.1.31.2, G4: Cakewalk SI-* VST2 editors fault in their own window code while the
// editor closes, Vst2Editor::~Vst2Editor, 5 reports from one user): the editor window's teardown runs inside the plugin
// guard (as onEditorFault's does). When the plugin faults there, the window object is left behind and LYNX goes on;
// the session notes it as an editor crash (so a later unclean end offers the plugin a separate process) and
// plugin-crashes.log lists it. The EditorHost keeps the plugin alive, so its name is read before.
void noteEditorCloseFault (const juce::String& name, int code)
{
    crashguard::note ((juce::String (crashreport::editorCrashStepPrefix) + name + " (" + crashguard::describe (code) + " while its window closed): left behind")
                          .toStdString());
    PluginHost::settingsFolder().getChildFile ("plugin-crashes.log")
        .appendText (juce::Time::getCurrentTime().toISO8601 (true) + "  " + name + "  editor close: " + crashguard::describe (code) + " 0x"
                     + juce::String::toHexString ((juce::int64) code) + "\n");
}

// Issue #495 (round 190xm, macOS: SynthMaster 2 FX / Synplant AU, Pro-Q 4 and Plastic Funeral CLAP): one `delete` freed
// the editor's view, destroyed the window and could release the plugin, all in one message callback; AppKit then
// touched the freed view (the window's first responder / focus ring) when the window's view left it and when the
// message's autorelease pool drained, outside the guard. Closing is two steps now, each in its own autorelease pool and
// inside the guard: the editor first (EditorHost::closeEditor, the window hidden and still alive), then the empty
// window, then the plugin's keep-alive (the plugin outlives its editor and its window). The second step runs on a later
// turn of the message loop for a close the user or the editor limit asked for and for orphans; at once when the
// project closes and when the editor opens again elsewhere (Detached, the wrapper's options).
struct ClosingHost
{
    EditorHost* host = nullptr;
    std::shared_ptr<void> keep; // (the plugin, until its window is gone)
    juce::String name;
};

std::vector<ClosingHost>& closingHosts()
{
    static std::vector<ClosingHost> list;
    return list;
}

void finishClosing (EditorHost* host)
{
    auto& list = closingHosts();
    const auto it = std::find_if (list.begin(), list.end(), [host] (const ClosingHost& c) { return c.host == host; });
    if (it == list.end())
        return;
    auto closing = std::move (*it);
    list.erase (it);
    if (const auto code = crashguard::run ([raw = closing.host] {
            JUCE_AUTORELEASEPOOL
            {
                delete raw;
            }
        });
        code != 0)
    {
        noteEditorCloseFault (closing.name, code);
        (void) new std::shared_ptr<void> (std::move (closing.keep)); // (left behind with its window, as before)
        return;
    }
    if (const auto code = crashguard::run ([&closing] {
            JUCE_AUTORELEASEPOOL
            {
                closing.keep = nullptr;
            }
        });
        code != 0)
        noteEditorCloseFault (closing.name, code);
}

void destroyHost (const juce::AudioPluginInstance* key, bool windowLater = false)
{
    auto& open = windows();
    const auto it = open.find (const_cast<juce::AudioPluginInstance*> (key));
    if (it == open.end())
        return;
    const auto name = it->first->getPluginDescription().name;
    auto* raw = it->second.release();
    open.erase (it);
    closingHosts().push_back ({ raw, raw->keepAlive(), name });
    if (const auto code = crashguard::run ([raw] {
            JUCE_AUTORELEASEPOOL
            {
                raw->closeEditor();
            }
        });
        code != 0)
    {
        // the editor faulted while it closed: its host is left behind with the plugin's keep-alive
        auto& list = closingHosts();
        if (const auto c = std::find_if (list.begin(), list.end(), [raw] (const ClosingHost& h) { return h.host == raw; }); c != list.end())
        {
            (void) new std::shared_ptr<void> (std::move (c->keep));
            list.erase (c);
        }
        noteEditorCloseFault (name, code);
        return;
    }
    if (windowLater)
        juce::MessageManager::callAsync ([raw] { finishClosing (raw); });
    else
        finishClosing (raw);
}

// every window whose second closing step is still to come (the project closes)
void finishAllClosing()
{
    while (! closingHosts().empty())
        finishClosing (closingHosts().front().host);
}

void closeHostOf (const juce::AudioPluginInstance* plugin)
{
    // close after leaving this callback (the window deletes itself); the empty window goes on a later turn (#495)
    juce::MessageManager::callAsync ([plugin] { destroyHost (plugin, true); });
}

// Round 190ao, "Pin on top": pinned plugin windows stay above LYNX's other secondary windows. Like them they are owned by
// the main window (WindowOwner: above LYNX, not above other programs); when another of those windows is brought in
// front of a pinned one, the pinned one is put back in front without being activated, so the keyboard stays where it
// is. Checked a few times a second while a window is pinned. Not while a dialog is open (it must stay reachable) or
// while LYNX is in the background.
void raisePinnedWindows()
{
    if (juce::Component::getNumCurrentlyModalComponents() > 0 || ! juce::Process::isForegroundProcess())
        return;
    auto& desktop = juce::Desktop::getInstance();
    std::vector<juce::Component*> order; // back to front
    std::vector<bool> pinned;
    for (int i = 0; i < desktop.getNumComponents(); ++i)
    {
        auto* c = desktop.getComponent (i);
        if (dynamic_cast<juce::TopLevelWindow*> (c) == nullptr || ! c->isVisible() || c->isAlwaysOnTop() || ! isOwnedByMainWindow (*c))
            continue;
        if (auto* window = dynamic_cast<juce::ResizableWindow*> (c); window != nullptr && window->isMinimised())
            continue;
        auto isPinned = false;
        for (const auto& [plugin, host] : windows())
            isPinned = isPinned || (&host->hostComponent() == c && host->pinnedOnTop());
        order.push_back (c);
        pinned.push_back (isPinned);
    }
    for (const auto i : pinontop::toRaise (pinned))
        order[(std::size_t) i]->toFront (false);
}

class PinKeeper final : public juce::Timer
{
public:
    void timerCallback() override
    {
        auto any = false;
        for (const auto& [plugin, host] : windows())
            any = any || host->pinnedOnTop();
        if (! any)
        {
            stopTimer();
            return;
        }
        raisePinnedWindows();
    }
};

void pinnedWindowsChanged()
{
    static auto* keeper = new PinKeeper(); // (never destroyed: a static Timer must not outlive the message manager)
    if (! keeper->isTimerRunning())
        keeper->startTimerHz (8);
}

// whether makeHost makes a docked frame (else a window of its own)
bool hostIsDocked (const juce::AudioPluginInstance& plugin, const PluginWindows::WrapperContext& context, const juce::String& title)
{
    // issue #191: opened from a floating panel window in the Clip-launch or Simple layout, a docked frame would be behind
    // that window (it lives in the main window): the editor opens as a window of its own this time (not saved)
    const auto fromFloating = layoutstyle::current() != layoutstyle::Style::pattern && openedFromFloatingPanel();
    return ! opensDetached (plugin, context, title) && ! fromFloating;
}

// `deferEditor` (round 190zy-C): a window of its own (never docked: the caller decided) opens with "Loading <plugin>..."
// and makes the editor after
std::unique_ptr<EditorHost> makeHost (std::shared_ptr<void> owner, juce::AudioPluginInstance& plugin, const juce::String& title,
                                      PluginWindows::WrapperContext context, bool deferEditor = false)
{
    if (! deferEditor && hostIsDocked (plugin, context, title))
        return std::make_unique<DockedPluginFrame> (std::move (owner), plugin, title, std::move (context), *dockWorkspace());
    return std::make_unique<PluginWindow> (std::move (owner), plugin, title, std::move (context), deferEditor);
}

// Issue #116: FL's plugin menu › Detached. The editor closes and opens again in the other host (never re-parented:
// some editors break when their native view changes parent); the choice is saved with the plugin in the project.
void setDetachedAndReopen (juce::AudioPluginInstance& plugin, bool detached, bool store)
{
    auto& open = windows();
    auto it = open.find (&plugin);
    if (it == open.end())
        return;
    auto keep = it->second->keepAlive();
    const auto title = it->second->hostTitle();
    const auto context = it->second->getContext();
    const auto songEntry = hasSongEntry (context);
    destroyHost (&plugin); // (round 190rp: inside the plugin guard)
    if (store && songEntry)
        context.engine->editSong ([find = context.find, detached] (Song& song) {
            if (auto* ref = find (song))
                ref->detached = detached;
        });
    else if (! songEntry) // (round 190ye: an ARA editor; kept for this run)
    {
        if (detached)
            detachedWithoutEntry()[&plugin] = title;
        else
            detachedWithoutEntry().erase (&plugin);
    }
    PluginWindows::open (std::move (keep), plugin, title, context);
}

// Closes the windows of plugins the engine no longer hosts (checked 4 times a second while a window is open; a removed
// adapter is released by the engine within a few frames, when the audio thread has let go of its last snapshot).
class OrphanReaper final : public juce::Timer
{
public:
    void timerCallback() override
    {
        auto& open = windows();
        bool any = false;
        for (const auto& [key, window] : open)
            any = any || window->orphaned();
        // issue #36: the window is the plugin's last owner here, so closing it frees the plugin; that happens from a
        // message of its own (editor first, then the plugin), not inside this timer callback while timers are running
        if (any && ! reaping)
        {
            reaping = true;
            juce::MessageManager::callAsync ([this] {
                reaping = false;
                auto& all = windows();
                std::vector<juce::AudioPluginInstance*> gone; // (round 190rp: each teardown inside the plugin guard)
                for (const auto& [key, window] : all)
                    if (window->orphaned())
                        gone.push_back (key);
                for (auto* key : gone)
                    destroyHost (key, true); // (round 190xm: the empty window on a later turn, issue #495)
                if (all.empty())
                    stopTimer();
            });
        }
        else if (open.empty())
            stopTimer();
    }

private:
    bool reaping = false;
};

OrphanReaper& reaper()
{
    static auto* r = new OrphanReaper(); // (never destroyed: a static Timer must not outlive the message manager)
    return *r;
}

// --- a fault inside a plugin's own editor window (issue #32, round 174a) ------------------------------------------
std::vector<PluginWindows::EditorCrash>& editorCrashList()
{
    static std::vector<PluginWindows::EditorCrash> list;
    return list;
}

#if JUCE_WINDOWS
// the module path belongs to this plugin: its file, or a file inside its bundle (a .vst3 / .clap folder)
bool moduleOfPlugin (const juce::String& module, const juce::AudioPluginInstance& plugin)
{
    const auto file = plugin.getPluginDescription().fileOrIdentifier;
    if (file.isEmpty())
        return false;
    return module.equalsIgnoreCase (file) || module.startsWithIgnoreCase (file.trimCharactersAtEnd ("\\/") + "\\");
}

// crashguard's claim: the open editor whose window (or, for a timer / thread message, whose plugin module) faulted
void* claimEditorWindow (void* window, const wchar_t* faultModule)
{
    const auto module = juce::String (faultModule);
    if (window == nullptr) // a timer / thread message: by the faulting module
    {
        for (const auto& [plugin, w] : windows())
            if (w->nativeHandle() != nullptr && moduleOfPlugin (module, *plugin))
                return w->nativeHandle();
        return nullptr;
    }
    // a message for one of the plugin's windows: a child of the editor's window, or a popup up its owner chain (LYNX
    // makes the editor window itself owned by the main window, so the walk stops at the first editor window). LYNX's
    // own frame window around the editor is not the plugin's.
    // a docked editor's frame is a child window of the main window (issue #116): its parents first
    for (auto p = static_cast<HWND> (window); p != nullptr && p != GetDesktopWindow(); p = GetAncestor (p, GA_PARENT))
        for (const auto& [plugin, w] : windows())
            if (auto* own = w->nativeHandle(); own != nullptr && p == static_cast<HWND> (own))
                return window != own ? own : nullptr;
    auto h = GetAncestor (static_cast<HWND> (window), GA_ROOT);
    for (int i = 0; i < 8 && h != nullptr; ++i)
    {
        for (const auto& [plugin, w] : windows())
            if (auto* own = w->nativeHandle(); own != nullptr && h == static_cast<HWND> (own))
                return window != own ? own : nullptr;
        const auto owner = GetWindow (h, GW_OWNER);
        h = owner != nullptr ? GetAncestor (owner, GA_ROOT) : nullptr;
    }
    return nullptr;
}

void onEditorFault (const crashguard::WindowFault& fault)
{
    juce::AudioPluginInstance* faulted = nullptr;
    for (const auto& [plugin, w] : windows())
        if (w->nativeHandle() == fault.rootWindow)
            faulted = plugin;
    const auto name = faulted != nullptr ? faulted->getPluginDescription().name : juce::String ("?");

    // the trace next to the crash / hang files; the session names it (a later report of this session carries it)
    const auto stamp = juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S");
    const auto folder = platform::settingsFile ("autosave");
    folder.createDirectory();
    const auto traceFile = folder.getChildFile ("editor-crash " + stamp + ".txt");
    safewrite::replaceWithText (traceFile, "LYNX: the editor of " + name + " crashed in its own window; LYNX closed the editor and went on\n"
                               + lynx::utf8text::toJuce (fault.trace));
    crashguard::note ((juce::String (crashreport::editorCrashStepPrefix) + name + " (" + crashguard::describe (fault.code) + " at "
                       + lynx::utf8text::toJuce (fault.where) + "), trace in autosave\\" + traceFile.getFileName())
                          .toStdString());
    PluginHost::settingsFolder().getChildFile ("plugin-crashes.log")
        .appendText (juce::Time::getCurrentTime().toISO8601 (true) + "  " + name + "  editor: " + crashguard::describe (fault.code) + " 0x"
                     + juce::String::toHexString ((juce::int64) fault.code) + " at " + lynx::utf8text::toJuce (fault.where) + "\n");
    editorCrashList().push_back ({ name, juce::String (crashguard::describe (fault.code)) + " at " + lynx::utf8text::toJuce (fault.where), traceFile });

    // close the editor from a message of its own (not inside the dispatch that faulted). Its teardown calls into the
    // plugin again (editor close): when that faults too, the window object is left behind (hidden) rather than
    // taking LYNX down
    auto* root = fault.rootWindow;
    juce::MessageManager::callAsync ([faulted, root] {
        auto& open = windows();
        if (auto it = open.find (faulted); faulted != nullptr && it != open.end() && it->second->nativeHandle() == root)
        {
            auto window = std::move (it->second);
            open.erase (it);
            auto* raw = window.release();
            if (const auto code = crashguard::run ([raw] { delete raw; }); code != 0)
                crashguard::note (("the editor's teardown crashed too (" + juce::String (crashguard::describe (code)) + "): left behind").toStdString());
        }
        crashguard::forgetWindow (root);
    });
}
#endif

void installEditorGuard()
{
   #if JUCE_WINDOWS
    static bool installed = false;
    if (installed)
        return;
    installed = true;
    crashguard::setWindowGuard (claimEditorWindow, onEditorFault);
    juce::lynxDispatchMessageHook = crashguard::dispatchGuarded;
   #endif
}


class ScanThread final : public juce::ThreadWithProgressWindow
{
public:
    ScanThread (AudioEngine& e, std::function<void (int)> done)
        : juce::ThreadWithProgressWindow (tr ("Scanning for plugins ({0})...", { platform::pluginFormatNames() }), true, true),
          engine (e),
          onDone (std::move (done))
    {
    }

    // called on the UI thread when the scan finishes (or is cancelled)
    void threadComplete (bool) override
    {
        if (onDone)
            onDone (found);

        juce::MessageManager::callAsync ([this] { delete this; });
    }

    void run() override
    {
        found = engine.getPluginHost().scan (engine.getPluginHost().pluginFolders(), [this] (float progress, const juce::String& file) {
            setProgress (progress);
            setStatusMessage (juce::File (file).getFileName());
            return ! threadShouldExit();
        });
    }

    int found = 0;

private:
    AudioEngine& engine;
    std::function<void (int)> onDone;
};
} // namespace

namespace PluginWindows
{
juce::String detachedWithoutEntryCheck (juce::AudioPluginInstance& plugin) { return detachedWithoutEntryCheckImpl (plugin); }

std::optional<juce::PopupMenu> wrapperMenuForSnapshot (juce::AudioPluginInstance& plugin)
{
    if (const auto it = windows().find (&plugin); it != windows().end())
        return it->second->buildWrapperMenu();
    return std::nullopt;
}

// The wrapper (FL's header and settings page) of a plugin window: a window of its own (Detached) or a docked frame
// (issue #116). Hotfix 0.1.31.2 (round 190ra; 10.net, Discord): this took only the Detached kind, so in a docked window
// the typing keyboard never went first (the window's keyboard button off: "Allow the plugin to handle keystrokes before
// the host does" unticked) and the plugin got every key: docked, the typing keyboard played nothing over a plugin.
static WrappedEditor* wrappedEditorOf (juce::Component& window)
{
    if (auto* host = dynamic_cast<EditorHost*> (&window))
        return dynamic_cast<WrappedEditor*> (host->contentNow());
    return nullptr;
}

bool letsHostProcessKeys (juce::Component& window)
{
    auto* wrapped = wrappedEditorOf (window);
    return wrapped != nullptr && wrapped->hostProcessesKeys();
}

bool saveSettingsPageShot (juce::Component& window, const juce::File& png)
{
    auto* wrapped = wrappedEditorOf (window);
    if (wrapped == nullptr)
        return false;
    wrapped->refreshKeyboardPriority(); // (the window's timer may not have run since the change)
    wrapped->showPage (1);
    const auto image = wrapped->createComponentSnapshot (wrapped->getLocalBounds(), true, 1.0f);
    wrapped->showPage (0);
    png.deleteFile();
    juce::FileOutputStream out (png);
    return out.openedOk() && juce::PNGImageFormat().writeImageToStream (image, out);
}

bool saveWindowShot (const juce::AudioPluginInstance& plugin, const juce::File& png, int page)
{
    const auto it = windows().find (const_cast<juce::AudioPluginInstance*> (&plugin));
    if (it == windows().end() || it->second->contentForShot() == nullptr)
        return false;
    it->second->pollNow();
    auto* content = it->second->contentForShot();
    auto* wrapped = dynamic_cast<WrappedEditor*> (content);
    const auto was = wrapped != nullptr ? wrapped->shownPage() : 0;
    if (wrapped != nullptr && page > 0)
        wrapped->showPage (page);
    const auto image = content->createComponentSnapshot (content->getLocalBounds(), true, 1.0f);
    if (wrapped != nullptr && page > 0)
        wrapped->showPage (was);
    png.deleteFile();
    juce::FileOutputStream out (png);
    return out.openedOk() && juce::PNGImageFormat().writeImageToStream (image, out);
}

std::optional<std::pair<juce::Rectangle<int>, juce::Rectangle<int>>> showWindowPage (const juce::AudioPluginInstance& plugin, int page)
{
    const auto it = windows().find (const_cast<juce::AudioPluginInstance*> (&plugin));
    auto* window = it != windows().end() ? dynamic_cast<juce::Component*> (it->second.get()) : nullptr;
    if (window == nullptr || it->second->contentForShot() == nullptr)
        return std::nullopt;
    if (auto* wrapped = dynamic_cast<WrappedEditor*> (it->second->contentForShot()); wrapped != nullptr && page >= 0)
        wrapped->showPage (page);
    return std::make_pair (window->getBounds(), it->second->contentForShot()->getLocalBounds());
}

void open (std::shared_ptr<void> owner, juce::AudioPluginInstance& plugin, const juce::String& title, WrapperContext context)
{
    auto& open = windows();

    if (auto it = open.find (&plugin); it != open.end())
    {
        it->second->bringToFront();
        editorlimit::touch (&plugin);
        return;
    }

    installEditorGuard(); // (issue #32: a fault in the plugin's own window closes the editor, not LYNX)
    // round 190gg (B4): the editor is made under the crash guard before any window exists (the host below then takes
    // the same one). A plugin that crashes making it is switched off like after a crash while playing, and the
    // "Plugin crashed" prompt says so; no window opens.
    crashguard::note (("making the editor of " + plugin.getName()).toStdString());
    // FL's wrapper Settings › GUI (round 190oh, P3): "DPI aware" off makes the editor and its window DPI-unaware
    // (Windows); "Scale editor dimensions" takes the size the editor reports in logical pixels. The default path (both
    // at FL's defaults) is unchanged: no scope, no property, no re-fit.
    const auto unaware = dpiUnawareEditor (plugin, context);
    const auto* ref = editorRef (context);
    const auto scaleDims = ref != nullptr && ref->scaleEditorDimensions && ! isSandboxedPlugin (plugin);
    if (ref != nullptr && isSandboxedPlugin (plugin)) // (its process makes the window: it gets the settings of now)
        setSandboxedEditorScaling (plugin, ref->dpiAware, ref->scaleEditorDimensions);
    std::optional<juce::ScopedDPIAwarenessDisabler> dpi;
    if (unaware)
        dpi.emplace();
    // Round 190zy-C (owner decision L4 A, ledger C-pluginWrapper 820578): a plugin's own editor takes from a few ms to over a
    // second to make (Surge XT 1.26 s, Valhalla 0.7 s), and the click on the plugin answered only then. A plugin in LYNX's
    // process with FL's wrapper, in a window of its own, now opens the wrapper at once with "Loading <plugin>..." in the
    // editor's place, and the editor is made (under the same crash guard) once that is on the screen (EditorHost::
    // finishLoading). Not deferred: a plugin in a separate process (its window is that process's; LYNX's part is instant),
    // a docked frame, an editor made DPI-unaware or with its dimensions scaled (made inside the scopes above), no wrapper.
    const auto deferEditor = context.engine != nullptr && context.find && ! isSandboxedPlugin (plugin) && ! unaware && ! scaleDims
                             && ! hostIsDocked (plugin, context, title) && plugin.getActiveEditor() == nullptr;
    OpenTrace::get().begin (plugin.getName());
    if (! deferEditor && ! callPluginFromUi (plugin, "making its editor", [&plugin] { plugin.createEditorIfNeeded(); }))
        return;
    if (! deferEditor)
        OpenTrace::get().mark ("editor_made");
    if (unaware || scaleDims)
        if (auto* editor = plugin.getActiveEditor())
            platform::setEditorScaling (*editor, unaware, scaleDims);
    // round 190oa (DF-130): the window keeps its place with the project (FL's wrapper record)
    const auto placeKey = placeKeyFor (context);
    open[&plugin] = makeHost (std::move (owner), plugin, title, std::move (context), deferEditor);
    dpi.reset();
    OpenTrace::get().mark ("frame_made");
    OpenTrace::get().waitingForEditorPaint = ! deferEditor && ! OpenTrace::get().file.isEmpty();
    if (auto* window = dynamic_cast<juce::Component*> (open[&plugin].get()); window != nullptr && placeKey.isNotEmpty())
    {
        windowplaces::tag (*window, placeKey);
        // round 190pw (PR #259): the window is the size of the page it shows, so a place kept while the Wrapper settings
        // showed is the wrong size for the editor it opens on: a fixed-size editor's window takes the editor's size
        // again (the place gives the position); a resizable one keeps the size the user gave it (a loading frame: when
        // its editor comes, EditorHost::finishLoading)
        if (auto* wrapped = dynamic_cast<WrappedEditor*> (open[&plugin]->contentNow());
            wrapped != nullptr && ! wrapped->isEditorResizable() && ! open[&plugin]->isLoading())
            wrapped->showPage (0);
    }
    if (auto* frame = dynamic_cast<DockedPluginFrame*> (open[&plugin].get())) // (the header gear's choice, PR #256)
        frame->rememberHeader (windowplaces::headerKey ("plugin", placeKey));
    // FL's "Limit the number of open plugin editors" (round 189o, core/EditorLimit.h): past 25, the oldest closes
    editorlimit::opened (&plugin, [k = &plugin] {
        editorlimit::forget (k);
        closeHostOf (k); // (closes after this callback)
    });
    if (! reaper().isTimerRunning())
        reaper().startTimerHz (4);
}

void setDockWorkspace (Workspace* workspace)
{
    dockWorkspace() = workspace;
}

void setDetached (juce::AudioPluginInstance& plugin, bool detached)
{
    setDetachedAndReopen (plugin, detached);
}

void setAllDetached (AudioEngine& engine, bool detached)
{
    // FL's Tools › Macros › "Switch all plugin editors to" (round 190i): the flag of every hosted plugin in one edit,
    // then each open editor that is in the other host opens again where it belongs now (those that can't dock stay)
    engine.editSong ([detached] (Song& song) { setAllPluginsDetached (song, detached); });
    for (auto* plugin : openPlugins())
        if (plugin != nullptr && canDock (*plugin) && isDocked (*plugin) == detached)
            setDetachedAndReopen (*plugin, detached, false);
}

bool isDocked (const juce::AudioPluginInstance& plugin)
{
    const auto it = windows().find (const_cast<juce::AudioPluginInstance*> (&plugin));
    return it != windows().end() && dynamic_cast<DockedPluginFrame*> (it->second.get()) != nullptr;
}

void* hostWindowHandle (const juce::AudioPluginInstance& plugin)
{
    const auto it = windows().find (const_cast<juce::AudioPluginInstance*> (&plugin));
    return it != windows().end() ? it->second->nativeHandle() : nullptr;
}

bool showPresetMenu (const juce::AudioPluginInstance& plugin)
{
    const auto it = windows().find (const_cast<juce::AudioPluginInstance*> (&plugin));
    auto* wrapped = it != windows().end() ? dynamic_cast<WrappedEditor*> (it->second->contentForShot()) : nullptr;
    if (wrapped != nullptr)
        wrapped->openPresetMenu();
    return wrapped != nullptr;
}

bool isPinnedOnTop (const juce::AudioPluginInstance& plugin)
{
    const auto it = windows().find (const_cast<juce::AudioPluginInstance*> (&plugin));
    return it != windows().end() && it->second->pinnedOnTop();
}

void setPinnedOnTop (juce::AudioPluginInstance& plugin, bool pinned)
{
    if (const auto it = windows().find (&plugin); it != windows().end())
        it->second->setPinnedOnTop (pinned);
}

void closeAll()
{
    std::vector<juce::AudioPluginInstance*> keys; // (round 190rp: each window's teardown inside the plugin guard)
    for (const auto& [key, window] : windows())
        keys.push_back (key);
    for (auto* key : keys)
        destroyHost (key);
    finishAllClosing(); // (round 190xm: the windows still closing, with their plugins' keep-alive)
    reaper().stopTimer();
}

void closeOrphans()
{
    reaper().timerCallback();
}

std::vector<juce::AudioPluginInstance*> openPlugins()
{
    std::vector<juce::AudioPluginInstance*> out;
    const auto* last = EditorHost::lastUsed();
    for (auto& [plugin, window] : windows())
        if (plugin == last)
            out.insert (out.begin(), plugin);
        else
            out.push_back (plugin);
    return out;
}

bool isOpen (const juce::AudioPluginInstance& plugin)
{
    return windows().count (const_cast<juce::AudioPluginInstance*> (&plugin)) > 0;
}

void close (const juce::AudioPluginInstance& plugin)
{
    destroyHost (&plugin); // (round 190rp: inside the plugin guard)
}

namespace
{
juce::AudioPluginInstance* instanceAt (AudioEngine& engine, AudioEngine::HostedSlot where)
{
    if (where.track < 0)
    {
        auto* p = dynamic_cast<PluginInstrument*> (engine.getChannelInstrument (where.channel).get());
        return p != nullptr ? &p->getInstance() : nullptr;
    }
    auto* p = dynamic_cast<PluginEffect*> (engine.getEffect (where.track, where.slot).get());
    return p != nullptr ? &p->getInstance() : nullptr;
}

const PluginRef* refAt (const Song& song, AudioEngine::HostedSlot where)
{
    if (where.track < 0)
        return where.channel >= 0 && where.channel < (int) song.channels.size() ? &song.channels[(std::size_t) where.channel].plugin : nullptr;
    if (where.track >= (int) song.mixer.size() || where.slot < 0 || where.slot >= (int) song.mixer[(std::size_t) where.track].effects.size())
        return nullptr;
    return &song.mixer[(std::size_t) where.track].effects[(std::size_t) where.slot].plugin;
}
} // namespace

int reload (AudioEngine& engine, const std::vector<AudioEngine::HostedSlot>& which)
{
    juce::StringArray names;
    for (const auto& w : which)
    {
        if (auto* instance = instanceAt (engine, w)) // (a window keeps the old instance alive)
            close (*instance);
        if (const auto* ref = refAt (engine.getSong(), w))
            names.add (lynx::utf8text::toJuce (ref->name));
    }
    const auto running = engine.reloadHostedPlugins (which);
    if (running < (int) which.size())
    {
        juce::StringArray failed;
        for (std::size_t i = 0; i < which.size(); ++i)
            if (instanceAt (engine, which[i]) == nullptr || engine.hostedPluginDown (which[i]))
                failed.addIfNotAlreadyThere (names[(int) i]);
        // round 190xt (audit C-pluginWrapper B02, "a dead end"): a notice that says what to do next, with the Plugin
        // manager one click away (as the "Couldn't open" notice), not a box with only OK
        ui::Notice n;
        n.kind = ui::Notice::Kind::problem;
        n.id = "plugin.notRestarted";
        n.text = tr ("{0} could not be started again.", { failed.joinIntoString (", ") });
        n.detail = tr ("Its slot keeps its settings. Check it in the Plugin manager, or save and open the project again.");
        if (ui::openPluginManager)
        {
            n.actionText = tr ("Plugin manager...");
            n.action = [] {
                if (ui::openPluginManager)
                    ui::openPluginManager();
            };
        }
        ui::notify (std::move (n));
    }
    return running;
}

void promptReload (AudioEngine& engine, AudioEngine::HostedSlot where, std::function<void()> reopen)
{
    const auto* ref = refAt (engine.getSong(), where);
    auto* instance = instanceAt (engine, where);
    if (ref == nullptr || instance == nullptr)
        return;
    const auto name = lynx::utf8text::toJuce (ref->name);
    // a plugin that ran inside LYNX can come back in a process of its own, where its next crash can't reach LYNX
    const auto offerSeparate = ! isSandboxedPlugin (*instance) && ! pluginSandboxEnabled() && ! ref->separateProcess && ! pluginAlwaysSeparate (name);
    auto options = juce::MessageBoxOptions()
                       .withIconType (juce::MessageBoxIconType::WarningIcon)
                       .withTitle (tr ("Plugin crashed"))
                       .withMessage (tr ("{0} crashed and was switched off.", { name }) + "\n\n"
                                     + tr ("Reload starts it again with the settings from the last save or backup."))
                       .withButton (tr ("Reload"));
    if (offerSeparate)
        options = options.withButton (tr ("Reload in a separate process"));
    options = options.withButton (tr ("Close"));
    juce::AlertWindow::showAsync (options, [&engine, where, offerSeparate, reopen = std::move (reopen)] (int result) {
        // (JUCE: the first button is 1, the last one 0)
        if (result == 2 && offerSeparate)
        {
            // FL's "Make bridged" for this plugin: the changed option makes it again, from the state captured last
            if (auto* p = instanceAt (engine, where))
                close (*p);
            engine.capturePluginStates();
            engine.editSong ([where] (Song& song) {
                if (auto* r = const_cast<PluginRef*> (refAt (song, where)))
                    r->separateProcess = true;
            });
            if (reopen && instanceAt (engine, where) != nullptr && ! engine.hostedPluginDown (where))
                reopen();
        }
        else if (result == 1 && reload (engine, { where }) == 1 && reopen)
            reopen();
    });
}

bool canAlwaysRunSeparately (const juce::String& plugin)
{
    return plugin.isNotEmpty() && plugin != "?" && ! pluginSandboxEnabled() && ! pluginAlwaysSeparate (plugin);
}

juce::String alwaysSeparateHint()
{
    return tr ("In a separate process, a plugin crash leaves LYNX SHARE running. Its window then opens on its own (no docking).");
}

CrashPrompt crashPrompt (const juce::String& plugin, bool onLoad)
{
    CrashPrompt p;
    p.title = tr ("Plugin crashed");
    p.reload = ! onLoad;
    p.separate = canAlwaysRunSeparately (plugin);
    p.message = tr ("{0} crashed and was switched off.", { plugin }) + "\n\n"
                + tr ("LYNX SHARE and your project kept running (an effect is bypassed, an instrument stays silent). Save your project.");
    if (p.reload)
    {
        p.message << " " << tr ("Reload starts it again with the settings from the last save or backup.");
        p.buttons.add (tr ("Reload"));
    }
    if (p.separate)
    {
        p.message << "\n\n" << alwaysSeparateHint();
        p.buttons.add (tr ("Always run {0} in a separate process", { plugin }));
    }
    p.buttons.add (tr ("Close"));
    return p;
}

std::unique_ptr<juce::Component> makeCrashPromptPanel (const juce::String& plugin, bool onLoad)
{
    const auto p = crashPrompt (plugin, onLoad);
    // (round 190oo, WG-6: the box the prompt really shows, AlertWindow::showAsync's: made by the look and feel, which
    // puts it on the one dialog frame; the buttons' results and keys are JUCE's, 1, 2, ... and 0 for the last)
    return std::unique_ptr<juce::Component> (juce::LookAndFeel::getDefaultLookAndFeel().createAlertWindow (
        p.title, p.message, p.buttons[0], p.buttons[1], p.buttons[2], juce::MessageBoxIconType::WarningIcon, p.buttons.size(), nullptr));
}

std::unique_ptr<juce::Component> makeCrashNoticePanel (const juce::String& plugin, bool offerSeparate)
{
    auto notice = std::make_unique<CrashNotice>();
    notice->setPluginName (plugin);
    notice->onReload = [] {};
    if (offerSeparate)
        notice->setSeparate ([] {}, plugin);
    notice->setSize (560, 220);
    return notice;
}

void alwaysRunSeparately (AudioEngine& engine, const juce::String& plugin)
{
    const auto name = plugin.toStdString();
    auto which = engine.downHostedPlugins (name);
    const auto& song = engine.getSong();
    for (std::size_t c = 0; c < song.channels.size(); ++c)
        if (song.channels[c].instrument == InstrumentKind::plugin && song.channels[c].plugin.name == name)
            which.push_back ({ (int) c, -1, -1 });
    for (std::size_t t = 0; t < song.mixer.size(); ++t)
        for (std::size_t k = 0; k < song.mixer[t].effects.size(); ++k)
            if (song.mixer[t].effects[k].kind == EffectKind::plugin && song.mixer[t].effects[k].plugin.name == name)
                which.push_back ({ -1, (int) t, (int) k });
    if (which.empty())
        which = engine.downHostedPlugins(); // (the crash names the plugin as it calls itself; the project may not)
    for (const auto& w : which)
        if (auto* instance = instanceAt (engine, w)) // (a window keeps the old instance alive)
            close (*instance);
    engine.capturePluginStates(); // (the running ones start from their current settings; a crashed one keeps its last)
    setPluginAlwaysSeparate (plugin, true);
    engine.editSong ([which] (Song& s) {
        for (const auto& w : which)
            if (auto* r = const_cast<PluginRef*> (refAt (s, w)))
                r->separateProcess = true; // (a changed option makes the plugin again: in its own process now)
    });
}

int editorCrashCount()
{
    return (int) editorCrashList().size();
}

std::vector<EditorCrash> editorCrashes()
{
    return editorCrashList();
}
namespace
{
// (round 190xd's check) a plugin in this process that says it is VST3, with an editor that notes when it first counts as
// showing, the moment JUCE's VST3 host attaches the plugin's view (a ComponentMovementWatcher, as JUCE's VST3 editor)
class AttachProbePlugin final : public juce::AudioPluginInstance
{
public:
    AttachProbePlugin()
        : AudioPluginInstance (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)) {}
    struct Seen
    {
        bool shown = false, insideOpen = false, hadPeer = false;
    } seen;
    bool opening = false;
    const juce::String getName() const override { return "LYNX attach probe"; }
    void fillInPluginDescription (juce::PluginDescription& d) const override
    {
        d.name = getName();
        d.pluginFormatName = "VST3";
        d.fileOrIdentifier = "lynx-attach-probe";
    }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override { b.clear(); }
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return new Editor (*this); }
    bool hasEditor() const override { return true; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

private:
    struct Editor final : juce::AudioProcessorEditor
    {
        explicit Editor (AttachProbePlugin& p) : juce::AudioProcessorEditor (p), probe (p), watcher (*this) { setSize (320, 200); }
        void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::darkslategrey); }
        struct Watcher final : juce::ComponentMovementWatcher
        {
            explicit Watcher (Editor& e) : juce::ComponentMovementWatcher (&e), editor (e) {}
            using juce::ComponentMovementWatcher::componentMovedOrResized;
            void componentMovedOrResized (bool, bool) override {}
            void componentPeerChanged() override {}
            void componentVisibilityChanged() override
            {
                auto& seen = editor.probe.seen;
                if (seen.shown || ! editor.isShowing())
                    return;
                seen.shown = true;
                seen.insideOpen = editor.probe.opening;
                seen.hadPeer = editor.getPeer() != nullptr;
            }
            Editor& editor;
        };
        AttachProbePlugin& probe;
        Watcher watcher;
    };
};
} // namespace

juce::String deferredAttachCheck (juce::String& log)
{
    juce::String result = "OK";
    const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
        log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
        if (! ok && result == "OK")
            result = "ERROR " + what;
    };
   #if ! (JUCE_LINUX || JUCE_WINDOWS)
    log << "skipped on this platform (the check pumps the message queue)\n";
    return result;
   #else
    const auto settle = [] (int ms) {
        const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
        do
        {
            for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
            juce::Thread::sleep (1);
        } while (juce::Time::getMillisecondCounter() < end);
    };
    auto probe = std::make_shared<AttachProbePlugin>();
    const auto deferredBefore = EditorHost::deferredAttachCount(), shownBefore = EditorHost::revealedOnScreenCount();
    probe->opening = true;
    open (probe, *probe, "LYNX attach probe");
    probe->opening = false;
    check ("the window opened", isOpen (*probe));
    check ("a VST3 editor in this process waits for its window", EditorHost::deferredAttachCount() == deferredBefore + 1);
    check ("its view was not attached inside open()", ! probe->seen.insideOpen && ! probe->seen.shown);
    for (int k = 0; k < 60 && ! probe->seen.shown; ++k)
        settle (20);
    check ("the view attached from the message loop afterwards", probe->seen.shown && ! probe->seen.insideOpen);
    check ("with the window's native window there", probe->seen.hadPeer);
    check ("the reveal counted it on the screen", EditorHost::revealedOnScreenCount() == shownBefore + 1);
    close (*probe);
    settle (100);
    check ("the window closed", ! isOpen (*probe));
    return result;
   #endif
}

namespace
{
// round 190zy-C: a stand-in plugin whose editor takes `makeMs` to make (as a big synth's does), counted
class SlowEditorProbe : public juce::AudioPluginInstance
{
public:
    explicit SlowEditorProbe (int ms, int width = 560)
        : AudioPluginInstance (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)), makeMs (ms), editorWidth (width) {}
    int made = 0;
    const int makeMs, editorWidth;
    const juce::String getName() const override { return "LYNX loading probe"; }
    void fillInPluginDescription (juce::PluginDescription& d) const override
    {
        d.name = getName();
        d.pluginFormatName = "CLAP";
        d.fileOrIdentifier = "lynx-loading-probe";
    }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override { b.clear(); }
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override
    {
        ++made;
        juce::Thread::sleep (makeMs);
        return new Editor (*this);
    }
    bool hasEditor() const override { return true; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

private:
    struct Editor final : juce::AudioProcessorEditor
    {
        explicit Editor (SlowEditorProbe& p) : juce::AudioProcessorEditor (p) { setSize (p.editorWidth, 300); }
        void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::darkslategrey); }
    };
};
} // namespace

juce::String loadingFrameCheck (juce::String& log, const juce::File& loadingPng)
{
    juce::String result = "OK";
    const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
        log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
        if (! ok && result == "OK")
            result = "ERROR " + what;
    };
   #if ! (JUCE_LINUX || JUCE_WINDOWS)
    juce::ignoreUnused (loadingPng);
    log << "skipped on this platform (the check pumps the message queue)\n";
    return result;
   #else
    const auto settle = [] (int ms) {
        const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
        do
        {
            for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
            juce::Thread::sleep (1);
        } while (juce::Time::getMillisecondCounter() < end);
    };
    AudioEngine engine (false);
    auto probe = std::make_shared<SlowEditorProbe> (300);
    WrapperContext context;
    context.engine = &engine;
    context.find = [] (Song&) -> PluginRef* { return nullptr; };
    const auto loadedBefore = EditorHost::loadedLaterCount();
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    open (probe, *probe, "LYNX loading probe", context);
    const auto openMs = juce::Time::getMillisecondCounterHiRes() - t0;
    check ("the window opened", isOpen (*probe));
    const auto it = windows().find (probe.get());
    auto* host = it != windows().end() ? it->second.get() : nullptr;
    auto* wrapped = host != nullptr ? dynamic_cast<WrappedEditor*> (host->contentNow()) : nullptr;
    check ("open() returned with the plugin's editor not made yet", probe->made == 0 && host != nullptr && host->isLoading(),
           juce::String (openMs, 1) + " ms");
    check ("the frame shows FL's wrapper with the loading body", wrapped != nullptr && wrapped->isLoading() && wrapped->getWidth() > 0);
    auto png = loadingPng;
    if (png == juce::File() && juce::SystemStats::getEnvironmentVariable ("LYNX_LOADING_SHOT", {}).isNotEmpty())
        png = juce::File (juce::SystemStats::getEnvironmentVariable ("LYNX_LOADING_SHOT", {}));
    if (png != juce::File() && wrapped != nullptr)
    {
        const auto image = wrapped->createComponentSnapshot (wrapped->getLocalBounds(), true, 1.0f);
        png.deleteFile();
        juce::FileOutputStream out (png);
        if (out.openedOk())
            juce::PNGImageFormat().writeImageToStream (image, out);
    }
    for (int k = 0; k < 100 && probe->made == 0; ++k)
        settle (20);
    settle (50);
    check ("the editor was made from the message loop afterwards, once", probe->made == 1 && EditorHost::loadedLaterCount() == loadedBefore + 1
           && host != nullptr && ! host->isLoading());
    auto* editor = probe->getActiveEditor();
    check ("the editor is in the frame, showing", editor != nullptr && wrapped != nullptr && editor->getParentComponent() == wrapped && editor->isShowing());
    check ("the frame took the editor's size", editor != nullptr && wrapped != nullptr && wrapped->getWidth() == 560 && editor->getWidth() == 560
                                                   && (wrapped->getHeight() - editor->getHeight() == 46 || wrapped->getHeight() - editor->getHeight() == 36),
           wrapped != nullptr ? juce::String (wrapped->getWidth()) + "x" + juce::String (wrapped->getHeight()) : juce::String());
    close (*probe);
    settle (100);
    check ("the window closed", ! isOpen (*probe));
    return result;
   #endif
}

juce::String popOutCheck (juce::String& log, const juce::File& shots)
{
    juce::String result = "OK";
    const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
        log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
        if (! ok && result == "OK")
            result = "ERROR " + what;
    };
   #if ! (JUCE_LINUX || JUCE_WINDOWS)
    juce::ignoreUnused (shots);
    log << "skipped on this platform (the check pumps the message queue)\n";
    return result;
   #else
    const auto settle = [] (int ms) {
        const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
        do
        {
            for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
            juce::Thread::sleep (1);
        } while (juce::Time::getMillisecondCounter() < end);
    };
    const auto find = [] (juce::Component* root, const juce::String& id) -> juce::Component* {
        std::function<juce::Component* (juce::Component*)> look = [&] (juce::Component* c) -> juce::Component* {
            if (c == nullptr)
                return nullptr;
            if (c->getComponentID() == id)
                return c;
            for (auto* child : c->getChildren())
                if (auto* hit = look (child))
                    return hit;
            return nullptr;
        };
        return look (root);
    };
    const auto save = [&shots] (juce::Component& c, juce::Rectangle<int> area, const juce::String& name) {
        if (shots == juce::File() || area.isEmpty())
            return;
        shots.createDirectory();
        const auto image = c.createComponentSnapshot (area, true, 2.0f);
        const auto file = shots.getChildFile (name);
        file.deleteFile();
        juce::FileOutputStream out (file);
        if (out.openedOk())
            juce::PNGImageFormat().writeImageToStream (image, out);
    };
    const auto extraWas = discover::popOutButton;
    discover::popOutButton = true;
    AudioEngine engine (false);
    auto probe = std::make_shared<SlowEditorProbe> (0);
    WrapperContext context;
    context.engine = &engine;
    context.find = [] (Song&) -> PluginRef* { return nullptr; };
    const juce::String title = "LYNX pop-out probe";
    const auto hostOf = [&probe]() -> EditorHost* {
        const auto it = windows().find (probe.get());
        return it != windows().end() ? it->second.get() : nullptr;
    };
    const auto loaded = [&] {
        for (int k = 0; k < 100 && (hostOf() == nullptr || hostOf()->isLoading()); ++k)
            settle (20);
        settle (60);
    };
    open (probe, *probe, title, context);
    loaded();
    const auto docking = canDock (*probe);
    log << "     docking=" << (int) docking << "\n";
    if (docking)
    {
        auto* frame = dynamic_cast<DockedPluginFrame*> (hostOf());
        check ("the window opens docked", frame != nullptr && isDocked (*probe));
        auto* button = dynamic_cast<juce::Button*> (find (frame, "plugin.popOut"));
        check ("its title strip has the pop-out button, left of minimise and close", button != nullptr && button->isVisible()
                                                                                      && button->getRight() <= frame->getWidth() - 2 * 20);
        if (frame != nullptr)
            save (*frame, frame->getLocalBounds().removeFromTop (24), "r1-plugin-title-docked.png");
        if (button != nullptr)
        {
            check ("its hint says what it does", button->getTooltip() == tr ("Detach: move this window anywhere, even outside LYNX"));
            button->triggerClick();
            settle (60);
            loaded();
        }
        check ("one click detaches it (FL's Detached)", isOpen (*probe) && ! isDocked (*probe) && opensDetached (*probe, context, title));
        auto* window = dynamic_cast<PluginWindow*> (hostOf());
        auto* back = dynamic_cast<juce::Button*> (find (window, "plugin.dockBack"));
        check ("the detached window's header offers Dock back", back != nullptr && back->isVisible());
        if (window != nullptr)
            if (auto* wrapped = dynamic_cast<WrappedEditor*> (window->contentNow()))
                save (*wrapped, wrapped->getLocalBounds().removeFromTop (juce::jmin (60, wrapped->getHeight())), "r1-plugin-header-detached.png");
        if (back != nullptr)
        {
            back->triggerClick();
            settle (60);
            loaded();
        }
        check ("Dock back docks it again", isOpen (*probe) && isDocked (*probe) && ! opensDetached (*probe, context, title));
        // the extra off: a window opened after has no button (FL's docked title)
        close (*probe);
        settle (60);
        discover::popOutButton = false;
        open (probe, *probe, title, context);
        loaded();
        auto* plain = dynamic_cast<DockedPluginFrame*> (hostOf());
        auto* none = dynamic_cast<juce::Button*> (find (plain, "plugin.popOut"));
        check ("with the extra off the docked title has no pop-out button", plain != nullptr && (none == nullptr || ! none->isVisible()));
        if (plain != nullptr)
            save (*plain, plain->getLocalBounds().removeFromTop (24), "r1-plugin-title-docked-extra-off.png");
        // round 192e: the presets are in the title strip of an editor of any width. One narrower than the strip under it needs
        // while it still holds them (at 125 and 150 % most are) left them at their old place there, a line too low
        for (const auto width : { 320, 380, 560, 700 })
        {
            discover::popOutButton = true;
            auto other = std::make_shared<SlowEditorProbe> (0, width);
            open (other, *other, title, context);
            settle (80);
            const auto it = windows().find (other.get());
            auto* frame192e = it != windows().end() ? dynamic_cast<DockedPluginFrame*> (it->second.get()) : nullptr;
            check ("an editor " + juce::String (width) + " px wide: the presets are in the title strip, left of its buttons",
                   frame192e != nullptr && ! frame192e->presetsInStripForCheck().isEmpty(),
                   frame192e != nullptr ? "frame " + juce::String (frame192e->getWidth()) + " wide, presets at " + frame192e->presetsAtForCheck().toString() : juce::String ("no docked frame"));
            if (frame192e != nullptr)
                save (*frame192e, frame192e->getLocalBounds().removeFromTop (80), "192e-plugin-title-" + juce::String (width) + ".png");
            close (*other);
            settle (40);
        }
    }
    else
    {
        auto* window = dynamic_cast<PluginWindow*> (hostOf());
        check ("docking is off here: the window is a window of its own", window != nullptr && ! isDocked (*probe));
        auto* back = dynamic_cast<juce::Button*> (find (window, "plugin.dockBack"));
        check ("and offers no Dock back (it can't dock)", back == nullptr || ! back->isVisible());
    }
    close (*probe);
    detachedWithoutEntry().erase (probe.get());
    settle (100);
    check ("the window closed", ! isOpen (*probe));
    discover::popOutButton = extraWas;
    return result;
   #endif
}

namespace
{
// round 192a: a resizable editor that answers every size as a VST3's view does through JUCE (checkSizeConstraint, inside the layout)
class LimitsProbe final : public SlowEditorProbe
{
public:
    enum class Kind { free, limited, restless };
    explicit LimitsProbe (Kind k) : SlowEditorProbe (0), kind (k) {}
    const Kind kind;
    int asked = 0; // sizes it was given
    juce::AudioProcessorEditor* createEditor() override { return new Editor (*this); }

private:
    struct Editor final : juce::AudioProcessorEditor
    {
        explicit Editor (LimitsProbe& p) : juce::AudioProcessorEditor (p), probe (p)
        {
            setResizable (true, false);
            setSize (480, 240);
            ready = true;
        }
        void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::darkslategrey); }
        void resized() override
        {
            if (! ready || answering)
                return;
            ++probe.asked;
            const juce::ScopedValueSetter<bool> guard (answering, true);
            const auto w = juce::jmax (240, getWidth());
            if (probe.kind == Kind::limited)
                setSize (w, w / 2);
            else if (probe.kind == Kind::restless)
                setSize (getWidth() + 11, getHeight() + 7);
        }
        LimitsProbe& probe;
        bool ready = false, answering = false;
    };
};
} // namespace

juce::String ownLimitsCheck (juce::String& log)
{
    using Kind = LimitsProbe::Kind;
    juce::String result = "OK";
    AudioEngine engine (false);
    auto song = Song::makeDefault();
    if (song.mixer.size() < 2)
        song.mixer = Song::defaultMixer (3);
    EffectSlot slot;
    slot.kind = EffectKind::plugin;
    slot.plugin.id = "CLAP-LimitsCheck192a";
    slot.plugin.name = "LYNX limits probe";
    slot.plugin.detached = true;
    song.mixer[1].effects = { slot };
    engine.setSong (song);
    const auto places = windowplaces::all();
    bool held = false;
    WrappedEditor::buttonHeldForTest() = [&held] { return held; };
    const juce::ScopeGuard back { [&places] {
        WrappedEditor::buttonHeldForTest() = nullptr;
        windowplaces::all() = places;
    } };

    for (const auto docked : { false, true })
        for (const auto kind : { Kind::free, Kind::limited, Kind::restless })
        {
            const juce::String name = juce::String (docked ? "docked, " : "own window, ") + (kind == Kind::free ? "a free view" : kind == Kind::limited ? "a view of 2:1" : "a view never content");
            const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
                log << (ok ? "ok   " : "FAIL ") << name << ": " << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
                if (! ok && result == "OK")
                    result = "ERROR " + name + ": " + what;
            };
            auto probe = std::make_shared<LimitsProbe> (kind);
            if (docked && ! canDock (*probe))
            {
                log << "     docking is off here\n";
                break;
            }
            engine.editSong ([docked] (Song& s) { s.mixer[1].effects[0].plugin.detached = ! docked; });
            windowplaces::all().erase (windowplaces::slotKey (1, 0));
            WrapperContext context;
            context.engine = &engine;
            context.find = [] (Song& s) -> PluginRef* { return s.mixer.size() > 1 && ! s.mixer[1].effects.empty() ? &s.mixer[1].effects[0].plugin : nullptr; };
            context.track = 1;
            context.slot = 0;
            struct Now { EditorHost* host = nullptr; juce::Component* window = nullptr; WrappedEditor* wrapped = nullptr; juce::Component* editor = nullptr; } now;
            const auto openIt = [&] {
                open (probe, *probe, "LYNX limits probe", context);
                const auto it = windows().find (probe.get());
                now = {};
                if (it == windows().end())
                    return false;
                now.host = it->second.get();
                now.window = dynamic_cast<juce::Component*> (now.host);
                now.wrapped = dynamic_cast<WrappedEditor*> (now.host->contentForShot()); // (its editor is made now)
                now.editor = probe->getActiveEditor();
                return now.window != nullptr && now.wrapped != nullptr && now.editor != nullptr;
            };
            const auto size = [] (const juce::Component& c) { return juce::String (c.getWidth()) + "x" + juce::String (c.getHeight()); };
            const auto sizes = [&] { return "view " + size (*now.editor) + " in " + size (*now.wrapped); };
            // the view fills its place: as wide as the window (or that is the narrowest the strip needs) and down to its end
            const auto whole = [&] {
                return std::abs (now.editor->getBottom() - now.wrapped->getHeight()) <= 2 && now.editor->getWidth() <= now.wrapped->getWidth() + 2;
            };
            // (a docked window is a native child window: its place is the workspace's, as fitDockedWindow has it)
            const auto* area = ! docked ? nullptr : editorDockArea() != nullptr ? editorDockArea() : static_cast<juce::Component*> (dockWorkspace());
            const auto where = [&] { return docked ? nativechild::boundsIn (*now.window, *area) : now.window->getBounds(); };
            const auto put = [&] (juce::Rectangle<int> r) {
                if (docked && nativechild::isAttached (*now.window))
                    nativechild::place (*now.window, *area, r);
                else
                    now.window->setBounds (r);
            };
            const auto pull = [&] (int w, int h) { // (by the mouse: the button is down)
                probe->asked = 0;
                const auto before = std::exchange (held, true);
                put (where().withSize (w, h));
                held = before;
            };
            const auto rest = [&] { // (as if the moment had passed, many times)
                int steps = 0;
                for (int i = 0; i < 20; ++i)
                    steps += now.wrapped->limitsRested() ? 1 : 0;
                return steps;
            };

            if (! openIt())
            {
                check ("the window opened", false);
                continue;
            }
            if (kind == Kind::restless) // (it answers the first size too: whole a moment later)
                rest();
            check ("opened whole", whole(), sizes());
            rest();
            put (where().withPosition (docked ? 10 : 60, docked ? 10 : 60));
            const auto place = where().getPosition();

            held = true; // pulled by its corner, the button still down
            pull (700, 500);
            const auto pulled = where();
            check ("while a button is held the window has the size it is pulled to", rest() == 0 && where() == pulled && pulled.getWidth() == 700 && pulled.getHeight() == 500,
                   size (*now.window));
            held = false;
            const auto steps = rest();
            check (kind == Kind::free ? "nothing to do after that" : "then it takes the view's size, in two steps at most",
                   whole() && (kind == Kind::free ? steps == 0 : steps >= 1 && steps <= LimitSteps::most) && probe->asked == 1,
                   sizes() + ", " + juce::String (steps) + " steps, " + juce::String (probe->asked) + " sizes given to the view");
            check ("where it was", where().getPosition() == place, where().getPosition().toString() + " after " + place.toString());
            const auto rested = where();
            check ("and rests", rest() == 0 && where() == rested);
            pull (120, 90);
            rest();
            check ("pulled very small: whole again", whole() && where().getPosition() == place, sizes());

            // the view asks for a size by itself (resizeView): at once, whatever is held
            held = true;
            now.editor->setSize (560, 280);
            held = false;
            if (kind == Kind::restless) // (it answers its own size as well)
                rest();
            check ("a size the view asks for is taken at once", whole() && now.editor->getWidth() >= 560, sizes());
            rest();

            if (docked)
            {
                const auto h = now.window->getHeight();
                put ({ 10, juce::jmax (0, area->getHeight() - h), juce::jmin (area->getWidth() - 20, 900), h });
                rest();
                check ("at the workspace's lower edge it does not grow out of it", where().getBottom() <= juce::jmax (h, area->getHeight()), where().toString());
            }
            else if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            {
                now.window->setBounds (display->userArea);
                const auto filled = where();
                check ("a window that fills its screen keeps its size", rest() == 0 && where() == filled, filled.toString());
                close (*probe);
                // a project saved with a size this view refuses
                windowplaces::all()[windowplaces::slotKey (1, 0)].bounds = display->userArea.withSizeKeepingCentre (640, 200);
                if (check ("opened again", openIt()); now.editor != nullptr)
                {
                    rest();
                    check ("a kept size it refuses: whole all the same", whole() && (kind != Kind::free || now.wrapped->getWidth() == 640), sizes());
                }
            }
            close (*probe);
            check ("closed", ! isOpen (*probe));
        }
    return result;
}

std::optional<std::pair<int, bool>> windowTab (const juce::AudioPluginInstance& plugin)
{
    const auto it = windows().find (const_cast<juce::AudioPluginInstance*> (&plugin));
    if (it == windows().end())
        return std::nullopt;
    if (auto* wrapped = dynamic_cast<WrappedEditor*> (it->second->contentForShot()))
        return std::make_pair (wrapped->shownPage(), wrapped->hasMiscTab());
    return std::nullopt;
}

// Round 191y (--selftest "round191y"): FL 2026's three tabs of a channel plugin's window [UI 191w gui/raw/s06, hints.png,
// s08, s09]. A stand-in plugin (560 x 300 editor) on channel 1 of an offline song opens with FL's wrapper: the strip has
// "Plugin editor", "Plugin options" and "Miscellaneous functions" in that order (the plug, the plug with a gear, the
// wrench), 44 px each; each tab shows its page and the window takes that page's size (FL resizes between them); the third
// is the channel window's Misc page of that channel, made the first time it is shown; back on the editor the window has
// the editor's size again. The same plugin on a mixer slot has FL's two tabs (no Misc). `shots`: the three tabs as PNGs.
juce::String tabsCheck (juce::String& log, const juce::File& shots)
{
    juce::String result = "OK";
    const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
        log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
        if (! ok && result == "OK")
            result = "ERROR " + what;
    };
   #if ! (JUCE_LINUX || JUCE_WINDOWS)
    juce::ignoreUnused (shots);
    log << "skipped on this platform (the check pumps the message queue)\n";
    return result;
   #else
    const auto settle = [] (int ms) {
        const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
        do
        {
            for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
            juce::Thread::sleep (1);
        } while (juce::Time::getMillisecondCounter() < end);
    };
    const auto save = [&shots, &settle] (juce::Component& c, const juce::String& name) {
        if (shots == juce::File() || c.getLocalBounds().isEmpty())
            return;
        settle (300); // (the tabs' click and hover fades are over: the picture shows them at rest)
        shots.createDirectory();
        const auto image = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
        const auto file = shots.getChildFile (name);
        file.deleteFile();
        juce::FileOutputStream out (file);
        if (out.openedOk())
            juce::PNGImageFormat().writeImageToStream (image, out);
    };
    AudioEngine engine (false);
    {
        auto song = Song::makeDefault();
        if (song.channels.empty())
            song.channels.emplace_back();
        engine.setSong (std::move (song));
        engine.dispatchPendingMessages();
    }
    auto probe = std::make_shared<SlowEditorProbe> (0);
    const auto hostOf = [&probe]() -> EditorHost* {
        const auto it = windows().find (probe.get());
        return it != windows().end() ? it->second.get() : nullptr;
    };
    const auto loaded = [&] {
        for (int k = 0; k < 100 && (hostOf() == nullptr || hostOf()->isLoading()); ++k)
            settle (20);
        settle (60);
    };
    const auto wrappedNow = [&]() -> WrappedEditor* { return hostOf() != nullptr ? dynamic_cast<WrappedEditor*> (hostOf()->contentForShot()) : nullptr; };
    const auto tabOf = [&] (const char* id) -> IconButton* {
        auto* w = wrappedNow();
        if (w == nullptr)
            return nullptr;
        for (auto* c : w->getChildren())
            if (c->getComponentID() == id)
                return dynamic_cast<IconButton*> (c);
        return nullptr;
    };
    const auto size = [] (juce::Component* c) { return c != nullptr ? c->getLocalBounds().getWidth() * 100000 + c->getLocalBounds().getHeight() : -1; };
    const auto text = [] (juce::Component* c) { return c != nullptr ? c->getLocalBounds().toString() : juce::String ("none"); };

    // ---- a channel's plugin
    WrapperContext context;
    context.engine = &engine;
    context.find = [] (Song& song) -> PluginRef* { return song.channels.empty() ? nullptr : &song.channels.front().plugin; };
    context.channel = true;
    open (probe, *probe, "LYNX tabs probe", context);
    loaded();
    auto* wrapped = wrappedNow();
    check ("the channel plugin's window opens with FL's wrapper", wrapped != nullptr && wrapped->hasMiscTab());
    auto* editorTab = tabOf ("plugin.tab.editor");
    auto* optionsTab = tabOf ("plugin.tab.options");
    auto* miscTab = tabOf ("plugin.tab.misc");
    check ("three tabs, all shown", editorTab != nullptr && optionsTab != nullptr && miscTab != nullptr && editorTab->isVisible() && optionsTab->isVisible()
                                        && miscTab->isVisible());
    if (editorTab == nullptr || optionsTab == nullptr || miscTab == nullptr || wrapped == nullptr)
    {
        close (*probe);
        settle (60);
        return result;
    }
    check ("in FL's order: Plugin editor, Plugin options, Miscellaneous functions, 44 px each",
           editorTab->getX() < optionsTab->getX() && optionsTab->getX() < miscTab->getX() && editorTab->getWidth() == 44 && optionsTab->getWidth() == 44
               && miscTab->getWidth() == 44,
           juce::String (editorTab->getX()) + " " + juce::String (optionsTab->getX()) + " " + juce::String (miscTab->getX()));
    check ("FL's names", editorTab->getTitle() == tr ("Plugin editor") && optionsTab->getTitle() == tr ("Plugin options")
                             && miscTab->getTitle() == tr ("Miscellaneous functions"),
           editorTab->getTitle() + " | " + optionsTab->getTitle() + " | " + miscTab->getTitle());
    check ("each hint starts with the tab's name", editorTab->getTooltip().startsWith (tr ("Plugin editor") + ": ")
                                                       && optionsTab->getTooltip().startsWith (tr ("Plugin options") + ": ")
                                                       && miscTab->getTooltip().startsWith (tr ("Miscellaneous functions")));
    check ("FL's icon meanings in LYNX's icons: the plug, the plug with a gear, the wrench",
           editorTab->getIcon() == Icon::pluginPicker && optionsTab->getIcon() == Icon::pluginOptions && miscTab->getIcon() == Icon::wrench);
    check ("it opens on the Plugin editor", wrapped->shownPage() == 0 && editorTab->getToggleState() && ! optionsTab->getToggleState()
                                                && ! miscTab->getToggleState() && wrapped->showsEditor());
    const auto editorSize = size (wrapped);
    const auto editorText = text (wrapped);
    save (*wrapped, "y1-tab-plugin-editor.png");
    optionsTab->triggerClick();
    settle (60);
    const auto optionsSize = size (wrapped);
    check ("Plugin options shows the wrapper settings", wrapped->shownPage() == 1 && optionsTab->getToggleState() && ! editorTab->getToggleState()
                                                            && ! wrapped->showsEditor());
    save (*wrapped, "y2-tab-plugin-options.png");
    check ("the Miscellaneous functions page is made only when it is first shown", [&] {
        for (auto* c : wrapped->getChildren())
            if (c->getComponentID() == "plugin.page.misc")
                return false;
        return true;
    }());
    miscTab->triggerClick();
    settle (60);
    const auto miscSize = size (wrapped);
    juce::Component* miscPage = nullptr;
    for (auto* c : wrapped->getChildren())
        if (c->getComponentID() == "plugin.page.misc")
            miscPage = c;
    auto expected = makeChannelMiscPage (engine, 0);
    check ("Miscellaneous functions shows the channel's Misc page, under the strip", wrapped->shownPage() == 2 && miscTab->getToggleState()
                                                                                       && miscPage != nullptr && miscPage->isVisible()
                                                                                       && miscPage->getY() > 0 && miscPage->getBottom() == wrapped->getHeight());
    // (its height + 1: the pages start on the strip's bottom line, as the Plugin options page)
    check ("at the Misc tab's own size (as the channel window's)", expected != nullptr && miscPage != nullptr
                                                                       && miscPage->getWidth() >= expected->getWidth()
                                                                       && juce::isPositiveAndNotGreaterThan (miscPage->getHeight() - expected->getHeight(), 1),
           text (miscPage) + " vs " + text (expected.get()));
    save (*wrapped, "y3-tab-misc.png");
    check ("the window takes each tab's own size (FL resizes between them)", editorSize != optionsSize && optionsSize != miscSize && editorSize != miscSize,
           editorText + " / " + juce::String (optionsSize) + " / " + juce::String (miscSize));
    check ("windowTab reports the third tab", windowTab (*probe) == std::make_optional (std::make_pair (2, true)));
    showWindowPage (*probe, 1);
    check ("showWindowPage moves between the tabs", wrapped->shownPage() == 1 && size (wrapped) == optionsSize);
    editorTab->triggerClick();
    settle (60);
    check ("back on the Plugin editor: the editor's size again", wrapped->shownPage() == 0 && wrapped->showsEditor() && size (wrapped) == editorSize
                                                                     && miscPage != nullptr && ! miscPage->isVisible(),
           text (wrapped) + " vs " + editorText);
    // a saved shot of the Misc page gives the shown tab back
    if (shots != juce::File())
        check ("a window shot of tab 2 keeps the tab shown", saveWindowShot (*probe, shots.getChildFile ("y4-shot-misc.png"), 2) && wrapped->shownPage() == 0);
    close (*probe);
    settle (100);
    check ("the window closed", ! isOpen (*probe));

    // ---- the same plugin on a mixer slot: FL's effect wrapper has the first two tabs
    WrapperContext effect;
    effect.engine = &engine;
    effect.find = [] (Song&) -> PluginRef* { return nullptr; };
    open (probe, *probe, "LYNX tabs probe", effect);
    loaded();
    auto* two = wrappedNow();
    auto* noMisc = tabOf ("plugin.tab.misc");
    auto* options2 = tabOf ("plugin.tab.options");
    check ("a mixer slot's plugin has two tabs: Plugin editor, Plugin options", two != nullptr && ! two->hasMiscTab() && options2 != nullptr
                                                                                   && options2->isVisible() && options2->getTitle() == tr ("Plugin options")
                                                                                   && (noMisc == nullptr || ! noMisc->isVisible()));
    if (two != nullptr)
    {
        two->showPage (2);
        check ("and asking it for tab 2 shows the editor", two->shownPage() == 0);
        save (*two, "y5-effect-two-tabs.png");
    }
    close (*probe);
    detachedWithoutEntry().erase (probe.get());
    settle (100);
    check ("its window closed", ! isOpen (*probe));
    return result;
   #endif
}
} // namespace PluginWindows

void scanPluginsWithProgress (AudioEngine& engine, std::function<void (int)> onDone)
{
    (new ScanThread (engine, std::move (onDone)))->launchThread(); // deletes itself when done
}

namespace
{
void toggleWrapperOption (AudioEngine& engine, const std::function<PluginRef* (Song&)>& find, juce::AudioPluginInstance* instance,
                          bool PluginRef::*option, bool recreates)
{
    if (recreates)
    {
        if (instance != nullptr && PluginWindows::isOpen (*instance))
            PluginWindows::close (*instance);
        engine.capturePluginStates(); // the new instance starts from the current settings
    }
    engine.editSong ([find, option] (Song& song) {
        if (auto* ref = find (song))
            ref->*option = ! (ref->*option);
    });
}
} // namespace

juce::Image wrapperSettingsSnapshot (AudioEngine& engine, std::function<PluginRef* (Song&)> find, juce::AudioPluginInstance& plugin,
                                     bool channel, int tab, float scale, int track, int slot)
{
    WrapperSettingsPage page (engine, std::move (find), plugin, channel, track, slot);
    page.setSize (520, page.preferredHeight());
    page.selectTab (tab);
    return page.createComponentSnapshot (page.getLocalBounds(), true, scale);
}

juce::PopupMenu pluginProcessingMenu (AudioEngine& engine, const PluginRef& current, juce::AudioPluginInstance* instance,
                                      std::function<PluginRef* (Song&)> find)
{
    auto toggle = [&engine, find, instance] (bool PluginRef::*option) {
        if (instance != nullptr)
            PluginWindows::close (*instance);
        engine.capturePluginStates(); // the new instance starts from the current settings
        engine.editSong ([find, option] (Song& song) {
            if (auto* ref = find (song))
                ref->*option = ! (ref->*option);
        });
    };

    juce::PopupMenu menu;
    menu.addItem (tr ("Use fixed size buffers (adds latency)"), true, current.fixedBuffers, [toggle] { toggle (&PluginRef::fixedBuffers); });
    // FL's options of fixed buffers (REA round 134): 2 ms blocks, or the whole device buffer
    menu.addItem (tr ("Process maximum size buffers (more latency, only when necessary)"), current.fixedBuffers, current.fixedBuffers && current.maxSizeBuffers,
                  [toggle] { toggle (&PluginRef::maxSizeBuffers); });
    // FL's "Use maximum buffer size from host" (REA round 139): the plugin is prepared for the host's largest block
    // instead of the fixed block (for plugins that need it to size their buffers)
    menu.addItem (tr ("Use maximum buffer size from host"), current.fixedBuffers, current.fixedBuffers && current.hostMaxBuffer,
                  [toggle] { toggle (&PluginRef::hostMaxBuffer); });
    // with Options › "Run plugins in a separate process" on, every plugin already runs in one
    const auto all = pluginSandboxEnabled();
    // a 32-bit plugin always runs in the 32-bit bridge: no "Make bridged" for it (FL's wrapper has none either, round 176a)
    const auto bits32 = instance != nullptr && isBridged32 (*instance);
    if (! bits32)
        menu.addItem (all ? tr ("Run in a separate process (on for all plugins in Options)") : tr ("Run in a separate process"), ! all,
                      all || current.separateProcess, [toggle] { toggle (&PluginRef::separateProcess); });
    // round 157a: this plugin always in its own process, in every project (e.g. after its editor crashed LYNX)
    if (! all && ! bits32 && ! current.name.empty())
    {
        const auto name = lynx::utf8text::toJuce (current.name);
        const auto always = pluginAlwaysSeparate (name);
        menu.addItem (tr ("Always run {0} in a separate process", { name }), true, always, [&engine, find, instance, name, always] {
            if (instance != nullptr)
                PluginWindows::close (*instance);
            engine.capturePluginStates();
            setPluginAlwaysSeparate (name, ! always);
            // this instance follows at once (a changed option re-creates it); others when their project opens
            engine.editSong ([find, on = ! always] (Song& song) { if (auto* ref = find (song)) ref->separateProcess = on; });
        });
        // round 192a: it runs separately because it crashed or stopped responding here before (the LYNX extra): forgotten here
        if (! always && pluginsRememberedAsCrashed().contains (name.trim(), true))
            menu.addItem (tr ("Forget that {0} crashed (from its next load it runs inside LYNX SHARE)", { name }), [name] { forgetPluginCrash (name); });
    }
    // FL's "Allow threaded processing" (on by default): off keeps this plugin on the audio thread itself, for plugins
    // that misbehave when called from several threads. Nothing is re-created.
    menu.addItem (tr ("Allow threaded processing"), true, current.threaded, [&engine, find] {
        engine.editSong ([find] (Song& song) {
            if (auto* ref = find (song))
                ref->threaded = ! ref->threaded;
        });
    });

    // FL's wrapper "Allow smart disable" (on by default): off = never skipped in silence, even with the slot's
    // "Smart disable" on (for plugins that misbehave when they are not called)
    menu.addItem (tr ("Allow smart disable"), true, current.allowSmartDisable, [&engine, find] {
        engine.editSong ([find] (Song& song) {
            if (auto* ref = find (song))
                ref->allowSmartDisable = ! ref->allowSmartDisable;
        });
    });

    // FL's wrapper "MIDI input port": the MIDI Out channels on this port play the plugin (REA_rodada133 §4)
    juce::PopupMenu ports;
    auto setPort = [&engine, find] (int port) {
        engine.editSong ([find, port] (Song& song) {
            if (auto* ref = find (song))
                ref->midiInPort = port;
        });
    };
    ports.addItem (tr ("None"), true, current.midiInPort < 0, [setPort] { setPort (-1); });
    for (int port = 0; port < 32; ++port)
        ports.addItem (tr ("Port {0}", { juce::String (port) }), true, current.midiInPort == port, [setPort, port] { setPort (port); });
    menu.addSubMenu (current.midiInPort >= 0 ? tr ("MIDI input port ({0})", { juce::String (current.midiInPort) }) : tr ("MIDI input port"), ports);
    return menu;
}

void addPluginItems (juce::PopupMenu& menu, AudioEngine& engine, bool instruments, std::function<void (PluginRef)> onChosen, juce::Component* owner,
                     std::function<void (ChannelDef)> onBuiltIn)
{
    // FL's way (round 151): the favourites right here, every other plugin in the picker ("More plugins...", FL's
    // list of every generator / effect with its categories, search and favourite stars). The old menu listed all
    // of them: hundreds of items in four columns on a PC with many plugins.
    // Online Sessions P5-A1 (round 190ai): a guest of a live session gets the plugins the host shares first, under
    // "On {host}'s computer", each marked "played by {host}"
    liveui::addSharedPluginItems (menu, instruments, onChosen);
    auto types = engine.getPluginHost().getKnownPlugins().getTypes();
    std::sort (types.begin(), types.end(), [] (const auto& a, const auto& b) { return a.name.compareIgnoreCase (b.name) < 0; });
    const auto& favourites = engine.getPluginHost().favourites();
    int kind = 0;
    for (const auto& type : types)
    {
        if (type.isInstrument != instruments)
            continue;
        PluginRef ref;
        ref.id = type.createIdentifierString().toStdString();
        ref.name = type.name.toStdString();
        if (engine.getPluginHost().isHidden (ref.id)) // (round 190qi: hidden in the Plugin manager)
            continue;
        ++kind;
        if (favourites.count (ref.id) == 0)
            continue;
        menu.addItem (juce::String::fromUTF8 ("\xe2\x98\x85 ") + type.name + " (" + type.manufacturerName + ")  [" + type.pluginFormatName + "]",
                      [&engine, ref, onChosen] {
                          engine.getPluginHost().notePluginPicked (ref.id); // (round 190qi: Recent)
                          onChosen (ref);
                      });
    }
    if (menu.getNumItems() > 0)
        menu.addSeparator();

    if (kind == 0 && ! onBuiltIn)
        menu.addItem (tr ("(no plugins found; use \"Scan for plugins\")"), false, false, [] {});
    else
        menu.addItem (kind == 1 ? (instruments ? tr ("More plugins... (1 instrument)") : tr ("More plugins... (1 effect)")) // (round 190bj)
                      : instruments ? tr ("More plugins... ({0} instruments)", { juce::String (kind) }) : tr ("More plugins... ({0} effects)", { juce::String (kind) }),
                      [&engine, instruments, onChosen, onBuiltIn, safe = juce::Component::SafePointer<juce::Component> (owner), hasOwner = owner != nullptr] {
                          showPluginPicker (
                              engine, instruments,
                              [onChosen, safe, hasOwner] (PluginRef ref) {
                                  if (! hasOwner || safe != nullptr)
                                      onChosen (ref);
                              },
                              ! onBuiltIn ? std::function<void (ChannelDef)>()
                                          : [onBuiltIn, safe, hasOwner] (ChannelDef c) {
                                                if (! hasOwner || safe != nullptr)
                                                    onBuiltIn (std::move (c));
                                            });
                      });

    menu.addSeparator();
    menu.addItem (tr ("Scan for plugins ({0})...", { platform::pluginFormatNames() }), [&engine] { engine.getPluginHost().startBackgroundScan(); });
}
} // namespace lynx

namespace lynx
{
std::vector<AutomationTarget> allPluginParameterTargets (juce::AudioPluginInstance& plugin, const AutomationTarget& base)
{
    std::vector<AutomationTarget> targets;
    if (base.kind != AutomationTargetKind::channelParam && base.kind != AutomationTargetKind::effectParam)
        return targets;
    const auto count = juce::jmin (plugin.getParameters().size(), midictl::ccBase); // (the indexes plugin parameters use)
    for (int i = 0; i < count; ++i)
    {
        auto t = base;
        t.param = i;
        targets.push_back (t);
    }
    return targets;
}

void addPluginWrapperItems (juce::PopupMenu& menu, AudioEngine& engine, juce::AudioPluginInstance& plugin, const AutomationTarget& base)
{
    // FL's "Spare state" section [PluginMenu Sparestate1], with FL's names (FL-native equivalents keep FL's names)
    const auto has = hasSpareState (plugin);
    menu.addSectionHeader (tr ("Spare state"));
    menu.addItem (tr ("Store in spare state"), [&plugin] { storeSpareState (plugin); });
    menu.addItem (tr ("Flip with spare state"), has, false, [&engine, &plugin] { flipSpareState (engine, plugin); });
    // FL's "Parameters" section [PluginMenu N51]: Link all parameters... (Browse parameters is left out: LYNX's
    // Browser does not list a plugin's parameters)
    const auto targets = allPluginParameterTargets (plugin, base);
    if (base.kind == AutomationTargetKind::none)
        return;
    menu.addSectionHeader (tr ("Parameters"));
    menu.addItem (tr ("Link all parameters..."), ! targets.empty(), false, [&engine, targets] { openRemoteControlSettings (engine, targets, false); });
    // FL's generator menu "CPU › Smart disable" (REA round 139 B6; the generator rule: round 190of): round 190ok (D2)
    if (base.kind == AutomationTargetKind::channelParam && base.index >= 0 && base.index < (int) engine.getSong().channels.size())
    {
        const auto channel = base.index;
        menu.addSectionHeader (tr ("CPU"));
        menu.addItem (tr ("Smart disable"), true, engine.getSong().channels[(std::size_t) channel].smartDisable, [&engine, channel] {
            engine.editSong ([channel] (Song& song) {
                if (channel < (int) song.channels.size())
                    song.channels[(std::size_t) channel].setSmartDisable (! song.channels[(std::size_t) channel].smartDisable);
            });
        });
    }
}
} // namespace lynx
