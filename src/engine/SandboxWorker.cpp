#include "engine/SandboxWorker.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <map>
#include <mutex>
#include <thread>
#include <vector>
#include <optional>

#include <juce_gui_extra/juce_gui_extra.h>

#include "core/Denormals.h"
#include "core/HostEnd.h"
#include "core/HostQueue.h"
#include "platform/LinuxRealtime.h"
#include "platform/NativeEmbed.h"
#include "platform/PowerThrottling.h"
#include "engine/BlocksHeldOff.h"
#include "engine/LeftKeys.h"
#include "engine/OwnActivity.h"
#include "engine/PluginSandbox.h"
#include "engine/SandboxShared.h"
#include "engine/TimedParameters.h"
#include "engine/PluginKeysWin.h"
#include "core/HostKeyGate.h"

#if JUCE_LINUX
 #include <dlfcn.h>
#elif JUCE_MAC
 #include <CoreGraphics/CoreGraphics.h>
 #include <objc/message.h>
 #include <objc/runtime.h>
#endif

// The child side of the plugin sandbox (split out of PluginSandbox.cpp in round 176a): the process that hosts plugins
// for LYNX — LYNX.exe --plugin-host, or the 32-bit bridge LYNX-bridge32.exe for 32-bit plugins. One plugin per process,
// or (round 190jg) a group of them: every message names its plugin's slot.

namespace lynx
{
using namespace sandboxipc;

#if JUCE_WINDOWS || LYNX_POSIX_SANDBOX
namespace
{
#if JUCE_MAC
// the pid of the active app ([NSWorkspace sharedWorkspace].frontmostApplication.processIdentifier, from C++)
pid_t frontmostPid()
{
    const auto send = (id (*) (id, SEL)) objc_msgSend;
    const id workspace = send ((id) objc_getClass ("NSWorkspace"), sel_registerName ("sharedWorkspace"));
    const id app = workspace != nil ? send (workspace, sel_registerName ("frontmostApplication")) : nil;
    return app != nil ? ((pid_t (*) (id, SEL)) objc_msgSend) (app, sel_registerName ("processIdentifier")) : 0;
}

// the window number of LYNX's frontmost normal window on screen (0: none)
long lynxFrontWindow()
{
    long number = 0;
    if (const auto list = CGWindowListCopyWindowInfo (kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID))
    {
        auto get = [] (CFDictionaryRef d, CFStringRef key) {
            long v = -1;
            if (const auto n = (CFNumberRef) CFDictionaryGetValue (d, key))
                CFNumberGetValue (n, kCFNumberLongType, &v);
            return v;
        };
        for (CFIndex i = 0; i < CFArrayGetCount (list) && number == 0; ++i) // front to back
        {
            const auto d = (CFDictionaryRef) CFArrayGetValueAtIndex (list, i);
            if (get (d, kCGWindowOwnerPID) == ::getppid() && get (d, kCGWindowLayer) == 0)
                number = get (d, kCGWindowNumber);
        }
        CFRelease (list);
    }
    return number;
}
#endif

class SandboxWindow final : public juce::DocumentWindow
{
public:
    explicit SandboxWindow (const juce::String& title)
        : DocumentWindow (title, sandboxhost::windowColour(), DocumentWindow::closeButton | DocumentWindow::minimiseButton)
    {
        setUsingNativeTitleBar (true);
        setIcon (sandboxhost::windowIcon());
       #if JUCE_WINDOWS
        all().push_back (this);
        if (hook == nullptr) // (this process's message thread: the plugin's view gets its keys here)
            hook = SetWindowsHookExW (WH_GETMESSAGE, keyHook, nullptr, GetCurrentThreadId());
       #endif
    }

   #if JUCE_WINDOWS
    ~SandboxWindow() override
    {
        auto& list = all();
        list.erase (std::remove (list.begin(), list.end(), this), list.end());
        if (list.empty() && hook != nullptr)
        {
            UnhookWindowsHookEx (hook);
            hook = nullptr;
        }
    }
   #endif

    // Keeps the window above LYNX's main window (`owner`: its HWND / X11 Window id, from the other process) instead of
    // above every program: it was always on top, covering LYNX's Wrapper settings and other apps (issue #8). False when
    // the platform can't (then it stays always on top, as before). Windows: not done — an owner in another process
    // attaches the two processes' input queues, so a plugin that hangs its window would freeze LYNX's too; there the
    // window stays on top but is hidden whenever LYNX's stand-in is not on screen (Wrapper settings, minimised, closed).
    // macOS: no owner across processes either, so the window follows which app is active instead.
    bool setOwner (juce::int64 owner)
    {
        if (owner == 0 || getWindowHandle() == nullptr)
            return false;
       #if JUCE_LINUX
        // WM_TRANSIENT_FOR across processes (X11 / XWayland), through our own connection to the display
        using OpenDisplay = void* (*) (const char*);
        using SetTransient = int (*) (void*, unsigned long, unsigned long);
        using Flush = int (*) (void*);
        static void* lib = dlopen ("libX11.so.6", RTLD_NOW | RTLD_LOCAL);
        if (lib == nullptr)
            return false;
        static auto* openDisplay = (OpenDisplay) dlsym (lib, "XOpenDisplay");
        static auto* setTransient = (SetTransient) dlsym (lib, "XSetTransientForHint");
        static auto* flush = (Flush) dlsym (lib, "XFlush");
        static void* display = openDisplay != nullptr ? openDisplay (nullptr) : nullptr;
        if (display == nullptr || setTransient == nullptr || flush == nullptr)
            return false;
        setTransient (display, (unsigned long) (juce::pointer_sized_int) getWindowHandle(), (unsigned long) owner);
        flush (display);
        return true;
       #elif JUCE_MAC
        // no cross-process owner on macOS: the window floats only while LYNX or this child is the active app, and
        // drops to a normal window (behind the other app) otherwise
        // shortcut: polled 4x a second, upgrade to NSWorkspaceDidActivateApplicationNotification in an .mm if it lags
        followLynx.startTimer (250);
        return true;
       #else
        return false;
       #endif
    }

    void closeButtonPressed() override { setVisible (false); }

    // A key the plugin's editor left unused (issue #99): LYNX never sees this process's keys, so it goes to LYNX's
    // shortcuts (Space plays, as with an in-process plugin window); Esc closes the window, as in LYNX's other windows.
    // Always used here: macOS would otherwise beep for every key. With the wrapper's box off (leftKeysToHost) only Esc counts.
    bool keyPressed (const juce::KeyPress& key) override
    {
        if (! oncePerPress.first (key))
            return true;
        if (key == juce::KeyPress::escapeKey)
            closeButtonPressed();
        else if (leftKeysToHost && onUnusedKey != nullptr)
            onUnusedKey (key);
        return true;
    }

    std::function<void (const juce::KeyPress&)> onUnusedKey;
    bool leftKeysToHost = true;
    // Round 196h (discussion #345): the plugin's Typing keyboard priority off ("LYNX first", PluginRef::hostKeysFirst): Space
    // goes to LYNX before the plugin sees it (Windows; keyHook). Only Space: this process doesn't know LYNX's other shortcuts.
    bool keysFirst = false;
    leftkeys::OncePerPress oncePerPress;
    // (discussion #345: JUCE's component around a VST3 view swallows every key it gets, so none came up to this window)
    leftkeys::Listener leftKeys { [this] (const juce::KeyPress& key, juce::Component&) { return keyPressed (key); } };

   #if JUCE_WINDOWS
private:
    static std::vector<SandboxWindow*>& all()
    {
        static std::vector<SandboxWindow*> windows;
        return windows;
    }
    static inline HHOOK hook = nullptr;
    static inline HostKeyGate gate;

    // Space pressed with the keyboard in the plugin's view of a window whose plugin has LYNX first: LYNX's, unless a text
    // field of the plugin is being typed into or a menu of it is open (pluginkeys::pluginKeepsKeys). Alt+Space stays the
    // system's window menu.
    static bool spaceFirst (HWND focus)
    {
        const auto root = GetAncestor (focus, GA_ROOT);
        for (auto* w : all())
            if (w->getWindowHandle() == (void*) root)
            {
                pluginkeys::trace ("sep space: keysFirst " + juce::String ((int) w->keysFirst) + " box " + juce::String ((int) w->leftKeysToHost));
                if (! w->keysFirst || ! w->leftKeysToHost || w->onUnusedKey == nullptr || (GetKeyState (VK_MENU) & 0x8000) != 0
                    || pluginkeys::pluginKeepsKeys (focus))
                    return false;
                int mods = 0;
                if (GetKeyState (VK_CONTROL) & 0x8000) mods |= juce::ModifierKeys::ctrlModifier;
                if (GetKeyState (VK_SHIFT) & 0x8000) mods |= juce::ModifierKeys::shiftModifier;
                w->onUnusedKey (juce::KeyPress (juce::KeyPress::spaceKey, juce::ModifierKeys (mods), ' '));
                return true;
            }
        return false;
    }

    // A thread WH_GETMESSAGE hook, as LYNX's own (ui/WindowOwner.cpp pluginKeyProc): a press LYNX took is all LYNX's, its
    // repeats (a held Space starts once) and its release too; the plugin gets none of it, not even the character.
public:
    // Discussion #345 (round 196h): a plugin made with JUCE 7 / 8 hooks this thread's messages too and takes the keys its view
    // uses before older hooks see them; the newest hook is called first, so this one is made again after a click into the
    // plugin's view and once its editor is on the screen (never from inside the hook's own call)
    static void queueHookRenewal()
    {
        static bool queued = false;
        if (queued || hook == nullptr)
            return;
        queued = true;
        juce::MessageManager::callAsync ([] {
            queued = false;
            if (hook == nullptr)
                return;
            UnhookWindowsHookEx (hook);
            hook = SetWindowsHookExW (WH_GETMESSAGE, keyHook, nullptr, GetCurrentThreadId());
        });
    }

private:
    static LRESULT CALLBACK keyHook (int code, WPARAM removal, LPARAM data)
    {
        auto* msg = reinterpret_cast<MSG*> (data);
        if (code == HC_ACTION && removal == PM_REMOVE && msg != nullptr && msg->hwnd != nullptr
            && (msg->message == WM_LBUTTONDOWN || msg->message == WM_RBUTTONDOWN || msg->message == WM_MBUTTONDOWN)
            && ! pluginkeys::ownJuceWindow (msg->hwnd))
            queueHookRenewal();
        if (code == HC_ACTION && removal == PM_REMOVE && msg != nullptr && msg->wParam == VK_SPACE
            && (msg->message == WM_KEYDOWN || msg->message == WM_KEYUP || msg->message == WM_SYSKEYDOWN || msg->message == WM_SYSKEYUP)
            && msg->hwnd != nullptr && msg->hwnd == GetFocus())
        {
            const auto focus = msg->hwnd;
            const auto down = msg->message == WM_KEYDOWN || msg->message == WM_SYSKEYDOWN;
            const auto repeat = (msg->lParam & (1 << 30)) != 0;
            if (gate.message ((std::size_t) VK_SPACE, down, repeat, [focus] { return spaceFirst (focus); }))
                msg->message = WM_NULL;
            if (down && ! repeat)
                pluginkeys::trace ("sep space down to " + pluginkeys::windowText (focus) + " taken " + juce::String ((int) (msg->message == WM_NULL)));
        }
        return CallNextHookEx (hook, code, removal, data);
    }
   #endif

   #if JUCE_MAC
private:
    juce::TimedCallback followLynx { [this] {
        const auto front = frontmostPid();
        const auto active = front == ::getppid() || front == ::getpid();
        if (active == isAlwaysOnTop())
            return;
        setAlwaysOnTop (active);
        // dropped to a normal window: macOS would leave it below LYNX's main window, so it goes back just above it
        if (const auto lynx = lynxFrontWindow(); ! active && lynx != 0 && getWindowHandle() != nullptr)
            if (const id window = ((id (*) (id, SEL)) objc_msgSend) ((id) getWindowHandle(), sel_registerName ("window")))
                ((void (*) (id, SEL, long, long)) objc_msgSend) (window, sel_registerName ("orderWindow:relativeTo:"), 1 /* NSWindowAbove */, lynx);
    } };
   #endif
};

// The bridge's x87 control word before plugin calls (32-bit x86 only: an old plugin's x87 maths follows it; LYNX's own
// 64-bit code never uses x87). FL's ilbridge.exe resets it the same way (REA_rodada68 §2.1, REA_rodada176a §3).
void applyFloatMode() noexcept
{
   #if defined(__i386__) && defined(__GNUC__)
    if (const auto cw = (unsigned short) sandboxhost::x87ControlWord(); cw != 0)
    {
        unsigned short now = 0;
        __asm__ volatile ("fnstcw %0" : "=m" (now));
        if (now != cw)
            __asm__ volatile ("fldcw %0" : : "m" (cw));
    }
   #endif
}

class SandboxWorker;

// Round 192a (core/HostEnd.h): this process ends when LYNX is done with it, whatever a plugin does. The thread runs from the
// start to the last moment (also through the app's own shutdown), so it and what it needs are never destroyed. It takes no
// lock and allocates nothing: the plugin that hangs may hold any of them. It ends the process without a word in the log, for
// the same reason; LYNX does not need one, it asked for it.
class EndGuard
{
public:
    static EndGuard& get()
    {
        static auto* g = new EndGuard();
        return *g;
    }

    void start()
    {
       #if ! JUCE_WINDOWS
        parent = ::getppid();
       #endif
        try
        {
            std::thread ([this] { run(); }).detach();
        }
        catch (...) {} // (no thread to be had: as before; LYNX itself ends a process that stays)
    }

    // the process is to end (the first call counts; any thread)
    void ask() noexcept
    {
        std::uint32_t none = 0;
        askedAt.compare_exchange_strong (none, stamp());
    }
    bool lynxIsGone() const noexcept { return gone.load(); }

    // Windows, LYNX's first message: there a process does not see that its parent ended
    void lynxIs (int pid)
    {
       #if JUCE_WINDOWS
        const auto h = OpenProcess (SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD) pid);
        FILETIME theirs {}, ours {}, unused1 {}, unused2 {}, unused3 {};
        if (h != nullptr && GetProcessTimes (h, &theirs, &unused1, &unused2, &unused3)
            && GetProcessTimes (GetCurrentProcess(), &ours, &unused1, &unused2, &unused3) && CompareFileTime (&theirs, &ours) <= 0)
        {
            if (const auto before = lynxProcess.exchange (h); before != nullptr)
                CloseHandle (before);
        }
        else if (h != nullptr)
            CloseHandle (h);
       #else
        juce::ignoreUnused (pid);
       #endif
    }

    // while the message thread saves or loads a plugin's state
    class InState
    {
    public:
        InState() noexcept : before (get().stateSince.exchange (stamp())) {}
        ~InState() { get().stateSince = before; }
        InState (const InState&) = delete;
        InState& operator= (const InState&) = delete;

    private:
        const std::uint32_t before; // (a plugin may run messages while it saves, and one of them ask for another state)
    };

private:
    EndGuard() : limits (hostend::limitsFrom (std::getenv ("LYNX_TEST_END_MS"))) {}

    static std::uint32_t stamp() noexcept { return juce::Time::getMillisecondCounter() | 1u; } // (0: not set)

    bool parentEnded() const noexcept
    {
       #if JUCE_WINDOWS
        const auto h = lynxProcess.load();
        return h != nullptr && WaitForSingleObject (h, 0) == WAIT_OBJECT_0;
       #else
        return parent > 1 && ::getppid() != parent;
       #endif
    }

    void run() noexcept
    {
        hostend::EndWatch watch (limits);
        for (;;)
        {
            std::this_thread::sleep_for (std::chrono::milliseconds (askedAt.load() == 0 ? 1000 : 250));
            if (! gone.load() && parentEnded())
            {
                gone = true; // (the message thread quits when it can: SandboxWorker::timerCallback)
                ask();
            }
            const auto asked = askedAt.load();
            if (asked == 0)
                continue;
            const auto now = stamp(), state = stateSince.load();
            if (watch.expired ((int) (now - asked), ownActivity(), state != 0 ? (int) (now - state) : -1))
            {
               #if JUCE_WINDOWS
                TerminateProcess (GetCurrentProcess(), 1);
               #else
                ::_exit (1);
               #endif
            }
        }
    }

    const hostend::Limits limits;
    std::atomic<std::uint32_t> askedAt { 0 }, stateSince { 0 };
    std::atomic<bool> gone { false };
   #if JUCE_WINDOWS
    std::atomic<HANDLE> lynxProcess { nullptr };
   #else
    pid_t parent = 0;
   #endif
};

// Round 191p: while the message thread makes a plugin and loads its state, this says twice a second in the shared block what
// the process does (alone) or what that thread does (other plugins run in the process too), so LYNX can tell a plugin that
// still loads from one that hangs (PluginSandbox.cpp createSandboxedPlugin). Made on the thread that opens the plugin.
class OpenReporter
{
public:
    OpenReporter (SharedBlock& b, bool alone)
        : thread ([this, &b, alone] {
              for (;;)
              {
                  auto a = alone ? ownActivity() : scanpolicy::ChildActivity {};
                  if (! alone)
                      a.cpuMs = opener.ms();
                  b.activityCpuMs = (std::uint32_t) a.cpuMs;
                  b.activityReadKb = (std::uint32_t) (a.readBytes / 1024);
                  b.activityFaults = (std::uint32_t) a.faults;
                  b.activityWindows = (std::uint32_t) a.windows;
                  ++b.activityBeat;
                  if (done.wait (500))
                      return;
              }
          })
    {
    }
    ~OpenReporter()
    {
        done.signal();
        thread.join();
    }

private:
    ThreadCpuClock opener;
    juce::WaitableEvent done { true };
    std::thread thread;
};

// One plugin of the process (round 190jg: a sandbox process may host several, Bitwig-style groups: per vendor or all
// plugins together). Each has its own shared block and doorbells and its own audio thread, so plugins of one group
// run as independently as in separate processes; only a crash takes the whole group.
class SandboxSlot final : private juce::Thread,
                          private juce::AudioProcessorParameter::Listener,
                          private juce::AudioPlayHead
{
public:
    SandboxSlot (SandboxWorker& w, int i) : Thread ("LYNX sandbox audio"), worker (w), slot (i) {}

    ~SandboxSlot() override
    {
        stopThread (2000);
        window.reset();
        if (plugin != nullptr)
            for (auto* p : plugin->getParameters())
                p->removeListener (this);
        plugin.reset();
    }

    juce::ValueTree open (const juce::ValueTree& message, bool alone); // (alone: no other plugin runs in the process)
    void handle (const juce::ValueTree& message);

    // Round 192a: the plugin set up again (another sample rate, an export's mode and back) on the message thread, where VST3
    // and CLAP want it. It was done on the audio thread, inside the next block: JUCE's VST3 host takes the message thread's
    // lock for it, and a plugin that waited on the message thread for that block stood still with it.
    // Neither thread waits for the other inside the plugin: readyForSetUp only says whether the audio thread is out of its
    // block (the worker asks again a little later, and answers messages meanwhile), and a block that comes during the set-up
    // waits outside the plugin, with its notes and parameter changes (LYNX plays silence for it meanwhile).
    bool readyForSetUp()
    {
        settingUp.store (true);
        return ! inBlock.load();
    }
    juce::ValueTree setUp (const juce::ValueTree& message, bool alone)
    {
        {
            const OpenReporter reporter (*shared, alone); // (LYNX has the patience of a plugin that is opened)
            const ScopedBlocksHeldOff noBlockComes;
            applyFloatMode();
            if (const auto rate = (double) message["rate"]; rate >= 1000.0 && rate <= 768000.0)
                sampleRate = rate;
            plugin->releaseResources();
            plugin->setNonRealtime ((bool) message["offline"]);
            prepareInBlock();
        }
        settingUp.store (false);
        return juce::ValueTree ("ok").setProperty ("latency", plugin->getLatencySamples(), nullptr);
    }

private:
    // the audio thread: false when the slot ends
    bool enterBlock()
    {
        for (;;)
        {
            inBlock.store (true); // (before the look at settingUp, as readyForSetUp does it the other way round: one sees the other)
            if (! settingUp.load())
                return true;
            inBlock.store (false);
            if (threadShouldExit())
                return false;
            Thread::sleep (1);
        }
    }

    void run() override
    {
        // the sandbox's audio thread gets the same FTZ/DAZ as LYNX's own audio threads (round 160: it had none)
        const lynx::ScopedFlushDenormals noDenormals;
        // Windows: MMCSS "Pro Audio" as LYNX's own audio threads, and no EcoQoS while LYNX is in the background (a
        // sandbox or bridge process inherits the window owner's Low QoS; round toolchain190gt)
        lynx::power::becomeProAudioThread();
        while (! threadShouldExit())
        {
            if (! channel.waitRequest (100))
                continue;
            if (! enterBlock())
                break;
            applyFloatMode();
            process();
            inBlock.store (false);
            channel.signalResponse();
        }
    }

    void process() noexcept
    {
        if (hang) // only in the timeout test
            for (int i = 0; i < 300 && ! threadShouldExit(); ++i) // (longer than LYNX waits for a late block, round 191p)
                Thread::sleep (100);
        if (shared->resetFirst != 0)
            plugin->reset();
        const auto frames = juce::jlimit (0, blockSize, (int) shared->frames);
        const auto& list = plugin->getParameters();
        for (int i = 0; i < std::min ((int) shared->paramCount, SharedBlock::maxParams); ++i)
            if (const auto k = shared->params[i].index; k >= 0 && k < list.size())
                list[k]->setValue (shared->params[i].value);

        midiBuffer.clear();
        for (int i = 0; i < std::min ((int) shared->midiCount, SharedBlock::maxMidi); ++i)
        {
            const auto& e = shared->midi[i];
            if (e.size >= 1 && e.size <= 3)
                midiBuffer.addEvent (e.bytes, e.size, juce::jlimit (0, juce::jmax (0, frames - 1), (int) e.offset));
        }

        // (pointers: the block's channels, then the spare ones of a plugin whose buses could not be fitted, #478)
        for (int c = 0; c < channels; ++c)
            if (c >= shared->channels || c >= SharedBlock::maxChannels)
                std::memset (pointers[(std::size_t) c], 0, sizeof (float) * (std::size_t) frames);
        // round 190jg: the parent's timed parameter changes, for the plugin's host (engine/TimedParameters.h)
        const auto timed = juce::jlimit (0, SharedBlock::maxTimed, (int) shared->timedCount);
        for (int k = 0; k < timed; ++k)
        {
            timedIndices[(std::size_t) k] = shared->timed[k].index;
            timedValues[(std::size_t) k] = shared->timed[k].value;
            timedOffsets[(std::size_t) k] = shared->timedOffsets[k];
        }
        juce::lynxTimedParamCount = timed;
        juce::lynxTimedParamIndices = timedIndices.data();
        juce::lynxTimedParamOffsets = timedOffsets.data();
        juce::lynxTimedParamValues = timedValues.data();
        const auto started = juce::Time::getHighResolutionTicks(); // (round 190zx: SharedBlock::childMs)
        if (frames > 0)
        {
            juce::AudioBuffer<float> buffer (pointers.data(), channels, frames);
            plugin->processBlock (buffer, midiBuffer);
        }
        shared->childMs = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - started) * 1000.0;
        juce::lynxTimedParamCount = 0;
        // (rollup 0.1.30) what the plugin sent out, for the parent's buffer
        int outCount = 0;
        if (frames > 0)
            for (const auto m : midiBuffer)
                if (m.numBytes >= 1 && m.numBytes <= 3 && outCount < SharedBlock::maxMidi)
                {
                    auto& e = shared->midiOut[outCount++];
                    e.offset = juce::jlimit (0, frames - 1, m.samplePosition);
                    e.size = (std::uint8_t) m.numBytes;
                    std::memcpy (e.bytes, m.data, (std::size_t) m.numBytes);
                }
        shared->midiOutCount = outCount;

        shared->paramOutCount = changed.drain (shared->paramsOut, SharedBlock::maxParams);
        shared->latency = plugin->getLatencySamples();
    }

    // the plugin's play head: the parent's position for the block being processed (only read inside processBlock)
    juce::Optional<PositionInfo> getPosition() const override { return shared != nullptr ? readTransport (shared->transport) : juce::Optional<PositionInfo>(); }

    // PluginHost's preparation, then issue #478's guard: a plugin with more channels than the shared block has its extra
    // buses switched off (it plays the channels that fit; before, the child died on its first block)
    void prepareInBlock()
    {
        sandboxhost::prepare (*plugin, sampleRate, blockSize);
        auto layout = plugin->getBusesLayout();
        if (fitBusesToBlock (layout))
        {
            auto mainOnly = layout;
            for (auto* buses : { &mainOnly.outputBuses, &mainOnly.inputBuses })
                for (int i = 1; i < buses->size(); ++i)
                    buses->getReference (i) = juce::AudioChannelSet::disabled();
            if (plugin->setBusesLayout (layout) || plugin->setBusesLayout (mainOnly))
                plugin->prepareToPlay (sampleRate, blockSize);
            trace ("child: buses fitted to the block, " + juce::String (plugin->getTotalNumInputChannels()) + " in / "
                   + juce::String (plugin->getTotalNumOutputChannels()) + " out");
        }
        updateChannels();
    }

    // the buffer's channels: the block's, and spare ones past it when the plugin refused to drop buses (it then gets
    // valid memory for every channel it processes, which LYNX does not hear)
    void updateChannels()
    {
        channels = juce::jmax (2, plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels());
        spare.resize ((std::size_t) juce::jmax (0, channels - SharedBlock::maxChannels));
        for (auto& s : spare)
            s.assign ((std::size_t) SharedBlock::maxFrames, 0.0f);
        pointers.resize ((std::size_t) channels);
        for (int c = 0; c < channels; ++c)
            pointers[(std::size_t) c] = c < SharedBlock::maxChannels ? shared->audio[c] : spare[(std::size_t) (c - SharedBlock::maxChannels)].data();
    }

    void parameterValueChanged (int index, float value) override { changed.push (index, value); }
    void parameterGestureChanged (int, bool) override {}

    SandboxWorker& worker;
    const int slot;
    std::unique_ptr<juce::AudioPluginInstance> plugin;
    std::unique_ptr<SandboxWindow> window;
    SandboxChannel channel;
    SharedBlock* shared = nullptr;
    int blockSize = 512, channels = 2;
    double sampleRate = 44100.0;
    std::vector<float*> pointers;
    std::vector<std::vector<float>> spare;
    std::atomic<bool> hang { false };
    std::atomic<bool> settingUp { false }, inBlock { false }; // (round 192a)
    juce::MidiBuffer midiBuffer;
    ParamQueue changed;
    std::array<int, SharedBlock::maxTimed> timedIndices {}, timedOffsets {};
    std::array<float, SharedBlock::maxTimed> timedValues {};
};

class SandboxWorker final : public juce::ChildProcessWorker, private juce::Timer
{
public:
    SandboxWorker()
    {
        startTimer (1000);
       #if JUCE_LINUX
        // round 192a (#572): LYNX's limit for real-time threads holds here too; a plugin that makes one of its own and overruns it
        // must not end the process
        limitWatch.startTimer (250);
       #endif
    }
    ~SandboxWorker() override
    {
        stopTimer();
        slots.clear();
    }

    // round 192a: the messages wait in a queue of their own (core/HostQueue.h: its rules), one is done per turn of the loop
    void handleMessageFromCoordinator (const juce::MemoryBlock& data) override
    {
        auto message = juce::ValueTree::readFromData (data.getData(), data.getSize());
        trace ("child: message " + message.getType().toString() + " slot " + message["slot"].toString());
        if (message.hasType ("lynx"))
        {
            EndGuard::get().lynxIs ((int) message["pid"]);
            return;
        }
        if (message.hasType ("end")) // LYNX is done with this process
        {
            EndGuard::get().ask();
            ending = true;
            const std::scoped_lock l (waitingLock);
            waiting.end ((bool) message["reads"], message);
        }
        else
        {
            const std::scoped_lock l (waitingLock);
            if (message.hasType ("close")) // (the user cancelled while the plugin waited in line: it is not made at all)
                waiting.forEach ([&message] (juce::ValueTree& m) {
                    if (m.hasType ("open") && m["slot"] == message["slot"])
                        m.setProperty ("cancelled", true, nullptr);
                });
            waiting.add (kindOf (message), message);
        }
        juce::MessageManager::callAsync ([this] { next(); });
    }

    void handleConnectionLost() override
    {
        trace ("child: connection lost");
        EndGuard::get().ask();
        ending = true;
        {
            const std::scoped_lock l (waitingLock);
            waiting.end (false, juce::ValueTree ("end"));
        }
        juce::MessageManager::callAsync ([] { juce::JUCEApplicationBase::quit(); });
    }

    // a reply to the parent's request (its sequence number goes back with it: a late reply is never taken for another)
    void reply (const juce::ValueTree& request, juce::ValueTree message)
    {
        message.setProperty ("seq", request["seq"], nullptr);
        send (message);
    }

    void send (const juce::ValueTree& message)
    {
        const auto data = encode (message);
        if (! sendMessageToCoordinator (data) && data.getSize() > wholeMessageBytes)
            handleConnectionLost();
    }

   #if JUCE_LINUX
    juce::TimedCallback limitWatch { [] { rt::promotePending(); } };
   #endif

private:
    static hostqueue::Kind kindOf (const juce::ValueTree& m)
    {
        using hostqueue::Kind;
        if (m.hasType ("getState"))
            return Kind::read;
        if (m.hasType ("showEditor") || m.hasType ("hideEditor") || m.hasType ("title") || m.hasType ("hasEditor"))
            return Kind::window;
        return m.hasType ("close") ? Kind::close : Kind::other;
    }

    void next()
    {
        if (holding && ! ending) // (a set-up waits for its plugin's block: what was sent after it waits too)
        {
            ++heldTurns;
            return;
        }
        std::optional<juce::ValueTree> message;
        {
            const std::scoped_lock l (waitingLock);
            message = waiting.next();
        }
        if (! message) // (one that was dropped at the end)
            return;
        if (message->hasProperty ("seq")) // round 192a: what LYNX counts against this process is the request it works on
            send (juce::ValueTree ("begin").setProperty ("seq", (*message)["seq"], nullptr));
        handle (*message);
    }

    // LYNX is gone (killed): the connection says so only after 11 s without its pings
    void timerCallback() override
    {
        if (EndGuard::get().lynxIsGone())
            juce::JUCEApplicationBase::quit();
    }

    // round 192a (SandboxSlot::setUp): when the plugin's audio thread is out of its block, asked again every 2 ms
    void setUp (const juce::ValueTree& message)
    {
        const auto it = slots.find ((int) message["slot"]);
        if (it == slots.end())
            reply (message, juce::ValueTree ("ok"));
        else if (it->second->readyForSetUp())
            reply (message, it->second->setUp (message, slots.size() == 1));
        else if (! ending) // (else: the plugin is not touched in the middle of its block, and nobody needs the set-up any more)
        {
            holding = true;
            juce::Timer::callAfterDelay (2, [this, message] { setUp (message); });
            return;
        }
        holding = false;
        for (; heldTurns > 0; --heldTurns)
            juce::MessageManager::callAsync ([this] { next(); });
    }

    void handle (const juce::ValueTree& message)
    {
        applyFloatMode();
        if (message.hasType ("setUp"))
        {
            setUp (message);
            return;
        }
        if (message.hasType ("end"))
        {
            juce::JUCEApplicationBase::quit();
            return;
        }
        const auto slot = (int) message.getProperty ("slot", 0);
        if (message.hasType ("open") && (bool) message["cancelled"])
        {
            reply (message, juce::ValueTree ("opened"));
            return;
        }
        if (message.hasType ("open"))
        {
            auto created = std::make_unique<SandboxSlot> (*this, slot);
            auto answer = created->open (message, slots.empty());
            if ((bool) answer["ok"])
                slots[slot] = std::move (created);
            reply (message, answer);
            return;
        }
        if (message.hasType ("close")) // (round 190jg) one plugin of the group goes; the process stays for the others
        {
            slots.erase (slot);
            return;
        }
        if (message.hasType ("crash")) // only in the crash-isolation test
            std::abort();
        if (const auto it = slots.find (slot); it != slots.end())
        {
            it->second->handle (message);
            return;
        }
        if (message.hasType ("getState") || message.hasType ("setState")) // (a slot that never opened: still answered)
            reply (message, juce::ValueTree (message.hasType ("getState") ? "state" : "ok"));
    }

    std::map<int, std::unique_ptr<SandboxSlot>> slots;
    std::mutex waitingLock;
    hostqueue::Queue<juce::ValueTree> waiting; // (waitingLock)
    std::atomic<bool> ending { false };
    bool holding = false; // (message thread: setUp)
    int heldTurns = 0;    // (the turns of next() to be made up for)
};

void SandboxSlot::handle (const juce::ValueTree& message)
{
    if (message.hasType ("getState"))
    {
        const EndGuard::InState reading;
        juce::ValueTree answer ("state");
        if (plugin != nullptr)
            answer.setProperty ("state", juce::String (sandboxhost::captureState (*plugin)), nullptr);
        worker.reply (message, answer);
    }
    else if (message.hasType ("setState"))
    {
        const EndGuard::InState loading;
        if (plugin != nullptr)
        {
            juce::MemoryBlock state;
            if (state.fromBase64Encoding (message["state"].toString()))
                plugin->setStateInformation (state.getData(), (int) state.getSize());
        }
        // Round 192a: the values it has now. A plugin (CLAP, VST2) need not tell its host that they changed, and LYNX showed the
        // ones from before. In the answer, not in the block's queue: that holds 4,096
        juce::ValueTree answer ("ok");
        if (plugin != nullptr)
        {
            juce::MemoryOutputStream values;
            for (const auto* p : plugin->getParameters())
                values.writeFloat (p->getValue());
            answer.setProperty ("values", values.getMemoryBlock(), nullptr);
            answer.setProperty ("load", message["load"], nullptr);
        }
        worker.reply (message, answer);
    }
    else if (message.hasType ("hang"))
        hang = true;
    else if (message.hasType ("hasEditor")) // (round 190zs: asked once, when a window needs it)
        worker.reply (message, juce::ValueTree ("editor").setProperty ("has", plugin != nullptr && plugin->hasEditor(), nullptr));
    else if (message.hasType ("showEditor") && plugin != nullptr && plugin->hasEditor())
    {
        // FL's wrapper Settings › GUI (round 190oh, P3), as in LYNX's own process (ui/PluginWindow.cpp): "DPI aware" off
        // makes the window and the editor DPI-unaware (Windows), "Scale editor dimensions" sizes it in logical pixels
       #if JUCE_WINDOWS
        const auto unaware = ! (bool) message.getProperty ("dpiAware", true);
       #else
        const auto unaware = false;
       #endif
        const auto scaleDims = (bool) message.getProperty ("scaleDims", false);
        std::optional<juce::ScopedDPIAwarenessDisabler> dpi;
        if (unaware)
            dpi.emplace();
        const auto title = message["title"].toString(); // (round 190zs, #521: LYNX's "<plugin> - <insert> (slot N)")
        if (window == nullptr)
        {
            window = std::make_unique<SandboxWindow> (title.isNotEmpty() ? title : plugin->getName());
            window->onUnusedKey = [this] (const juce::KeyPress& key) {
                worker.send (juce::ValueTree ("key").setProperty ("code", key.getKeyCode(), nullptr)
                                                    .setProperty ("mods", key.getModifiers().getRawFlags(), nullptr)
                                                    .setProperty ("char", (int) key.getTextCharacter(), nullptr));
            };
            if (auto* ed = plugin->createEditorIfNeeded())
            {
                if (unaware || scaleDims)
                    platform::setEditorScaling (*ed, unaware, scaleDims);
                window->setContentOwned (ed, true);
                if (plugin->getPluginDescription().pluginFormatName == "JSFX") // (its display takes the size the user gives it; round 193a)
                    window->setResizable (ed->isResizable(), false);
                window->leftKeys.listenTo (*ed);
            }
            window->centreWithSize (window->getWidth(), window->getHeight());
        }
        window->leftKeysToHost = (bool) message.getProperty ("leftKeys", true);
        window->keysFirst = (bool) message.getProperty ("keysFirst", false);
        if (! window->isOnDesktop())
            window->addToDesktop(); // (the native window exists before it is shown: its owner is set first)
        window->setAlwaysOnTop (! window->setOwner ((juce::int64) message["owner"]));
        if (title.isNotEmpty())
            window->setName (title);
        window->setVisible (true);
        window->toFront (true);
       #if JUCE_WINDOWS
        SandboxWindow::queueHookRenewal(); // (the plugin's view, and its own hook, are there now or a moment later)
        juce::Timer::callAfterDelay (600, [] { SandboxWindow::queueHookRenewal(); });
       #endif
        // round 190zs (#521): the title written again once the window is shown (a window manager that read it before it
        // was there gets a property change)
        if (auto* peer = window->getPeer())
            peer->setTitle (window->getName());
    }
    else if (message.hasType ("title") && window != nullptr && message["title"].toString().isNotEmpty())
        window->setName (message["title"].toString());
    else if (message.hasType ("keys") && window != nullptr)
        window->leftKeysToHost = (bool) message["toHost"], window->keysFirst = (bool) message["first"];
    else if (message.hasType ("hideEditor") && window != nullptr)
        window->setVisible (false);

    if (message.hasType ("showEditor")) // (round 192a: LYNX's stand-in says what it waits for until then)
        worker.reply (message, juce::ValueTree ("ok"));
}

juce::ValueTree SandboxSlot::open (const juce::ValueTree& message, bool alone)
{
    juce::ValueTree reply ("opened");
    if (const auto format = sandboxFormatOf ("LYNX_TEST_HOST_FORMAT"); format > 1) // (an older one says none)
        reply.setProperty ("format", format, nullptr);
    auto fail = [&] (const juce::String& why) {
        reply.setProperty ("error", why, nullptr);
        return reply;
    };

    const auto base = message["shm"].toString();
    auto otherVersion = false;
    if (! channel.open (base, otherVersion)) // (an older LYNX shows this text as it is; this one has its own, PluginSandbox.cpp)
        return fail (! otherVersion ? "shared memory unavailable"
                     : sizeof (void*) == 4 ? "LYNX-bridge32.exe is from another version of LYNX SHARE. Install LYNX SHARE again."
                                           : "LYNX SHARE was updated while it was running. Close it and start it again.");
    shared = channel.block();
    const OpenReporter reporter (*shared, alone); // (round 191p: until the plugin is open)

    juce::PluginDescription description;
    const auto xml = juce::parseXML (message["description"].toString());
    if (xml == nullptr || ! description.loadFromXml (*xml))
        return fail ("invalid plugin description");

    sampleRate = (double) message["sampleRate"];
    blockSize = juce::jlimit (16, SharedBlock::maxFrames, (int) message["blockSize"]);
    juce::String error;
    applyFloatMode();
    trace ("child: open " + description.name); // (round 190zs, follow-up 5a: where an instance's open goes)
    sandboxhost::setProjectFolder (message["projectFolder"].toString());
    plugin = sandboxhost::open (description, sampleRate, blockSize, error);
    trace ("child: made");
    if (plugin == nullptr)
        return fail (error.isEmpty() ? juce::String ("the plugin failed to open") : error);

    plugin->setPlayHead (this); // the host's position of each block (SharedBlock::transport)
    prepareInBlock();
    trace ("child: prepared");
    if (const auto state = message["state"].toString(); state.isNotEmpty())
    {
        juce::MemoryBlock block;
        if (block.fromBase64Encoding (state))
            plugin->setStateInformation (block.getData(), (int) block.getSize());
        updateChannels(); // (a state may change the plugin's buses)
    }

    reply.setProperty ("ins", plugin->getTotalNumInputChannels(), nullptr);
    reply.setProperty ("outs", plugin->getTotalNumOutputChannels(), nullptr);
    reply.setProperty ("midiIn", plugin->acceptsMidi(), nullptr);
    reply.setProperty ("midiOut", plugin->producesMidi(), nullptr);
    // round 190zs (follow-up 5a): not asked of a VST3 here (JUCE makes and destroys its editor view to answer): the
    // parent asks "hasEditor" when a window needs it
    reply.setProperty ("editor", description.pluginFormatName == "VST3" ? -1 : (int) plugin->hasEditor(), nullptr);
    reply.setProperty ("tail", plugin->getTailLengthSeconds(), nullptr);
    reply.setProperty ("latency", plugin->getLatencySamples(), nullptr);
   #if LYNX_POSIX_SANDBOX
    reply.setProperty ("pid", (int) ::getpid(), nullptr);
   #elif JUCE_WINDOWS
    reply.setProperty ("pid", (int) GetCurrentProcessId(), nullptr);
   #endif
    trace ("child: state set");
    reply.setProperty ("state", juce::String (sandboxhost::captureState (*plugin)), nullptr);
    trace ("child: state captured");

    juce::ValueTree params ("params");
    const auto& list = plugin->getParameters();
    for (int i = 0; i < list.size(); ++i)
    {
        auto* p = list[i];
        juce::ValueTree info ("p");
        info.setProperty ("name", p->getName (128), nullptr);
        info.setProperty ("label", p->getLabel(), nullptr);
        info.setProperty ("default", p->getDefaultValue(), nullptr);
        info.setProperty ("value", p->getValue(), nullptr);
        info.setProperty ("steps", p->getNumSteps(), nullptr);
        info.setProperty ("discrete", p->isDiscrete(), nullptr);
        if (auto* hosted = dynamic_cast<juce::HostedAudioProcessorParameter*> (p))
            info.setProperty ("id", hosted->getParameterID(), nullptr);
        else
            info.setProperty ("id", juce::String (i), nullptr);
        params.appendChild (info, nullptr);
        p->addListener (this);
    }
    reply.appendChild (params, nullptr);

    midiBuffer.ensureSize (8192);
    startThread (juce::Thread::Priority::highest);
    trace ("child: parameters listed, audio thread started");
    reply.setProperty ("ok", true, nullptr);
    return reply;
}

std::unique_ptr<SandboxWorker>& worker()
{
    static std::unique_ptr<SandboxWorker> w;
    return w;
}
} // namespace

// (tests, round 191o: LYNX_TEST_HOST_PRINTS=<file> makes the process print 200 KB to stdout and stderr, as a plugin that
// reports a lot does, then write the file: it is there only when printing did not stop the process)
static void printAsATest()
{
    const auto path = juce::SystemStats::getEnvironmentVariable ("LYNX_TEST_HOST_PRINTS", {});
    if (path.isEmpty())
        return;
    const auto line = juce::String::repeatedString ("x", 1023) + "\n";
    juce::int64 printed = 0;
    for (int i = 0; i < 200; ++i)
    {
       #if JUCE_WINDOWS
        DWORD wrote = 0;
        if (const auto out = GetStdHandle (i % 2 == 0 ? STD_OUTPUT_HANDLE : STD_ERROR_HANDLE); out != nullptr && out != INVALID_HANDLE_VALUE)
            WriteFile (out, line.toRawUTF8(), 1024, &wrote, nullptr);
        printed += wrote;
       #else
        printed += juce::jmax ((ssize_t) 0, ::write (i % 2 == 0 ? STDOUT_FILENO : STDERR_FILENO, line.toRawUTF8(), 1024));
       #endif
    }
    juce::File (path).replaceWithText (juce::String (printed));
}

bool runPluginSandboxWorker (const juce::String& commandLine)
{
    if (! commandLine.contains (pluginSandboxId))
        return false;
    trace ("child: " + commandLine);
    printAsATest();
   #if JUCE_LINUX || JUCE_BSD
    ::setenv ("LYNX_FIX661", "0", 1); // (round 192a, #567: an LV2 view in this process's own window is sized as in 0.1.35.1)
   #endif
    // (macOS: kept out of the Dock and ⌘Tab by initialise()'s first call, platform/HelperDock.h, issue #385; it replaces
    // the TransformProcessType to a UI element that was here, which the launch's finishing could undo)
    worker() = std::make_unique<SandboxWorker>();
    // (a patient connection, as in SandboxProcess::start: it is lost when LYNX closes it. That LYNX's process ended is
    // EndGuard's to see, every second)
    if (! worker()->initialiseFromCommandLine (commandLine, pluginSandboxId, patientWorkerConnectionMs))
    {
        worker().reset();
        return false;
    }
    EndGuard::get().start(); // (only here: it is a plugin's process for sure. No message was handled yet, so no plugin runs)
    // round 192a: LYNX knows its process before a plugin runs in it (the answer to "open" never comes from one that hangs)
   #if JUCE_WINDOWS
    const auto pid = (int) GetCurrentProcessId();
   #else
    const auto pid = (int) ::getpid();
   #endif
    worker()->send (juce::ValueTree ("hello").setProperty ("pid", pid, nullptr));
    return true;
}

void shutdownPluginSandboxWorker()
{
    if (worker() != nullptr)
        EndGuard::get().ask(); // (a plugin may hang in its destructor, here)
    worker().reset();
}
#else
bool runPluginSandboxWorker (const juce::String&) { return false; }
void shutdownPluginSandboxWorker() {}
#endif
} // namespace lynx
