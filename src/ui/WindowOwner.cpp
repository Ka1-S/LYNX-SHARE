#include "core/EscClose.h"
#include "engine/SafeWrite.h"
#include "ui/WindowOwner.h"
#include "ui/I18n.h"
#include "ui/WindowHints.h"
#include "ui/WindowHintsX11.h"
#include "engine/PluginSandbox.h"
#include "engine/StuckExport.h"
#include "core/HostKeyGate.h"
#include "ui/NativeChild.h"
#include "ui/WindowPlaces.h"
#include "ui/Workspace.h"
#include "core/DockStack.h"
#include "core/LayoutStyle.h"

#include "core/WindowFit.h"

#include "ui/LogoData.h"
#include "ui/Theme.h"
#include "ui/ImageCaches.h"
#include "platform/Paths.h"
#include "platform/CrashGuard.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <ctime>

namespace juce
{
bool lynxSwitchedOff (const char* name); // (a JUCE fix's LYNX_FIX<n>=0, in a test only; cmake/LynxPatchJuce.cmake)
extern int lynxMenuForegroundOverride; // (issue #541: cmake/LynxPatchJuce.cmake fix 610, juce_PopupMenu.cpp)
int lynxStopProgressWindows(); // (round 192b: fix 682, juce_ThreadWithProgressWindow.cpp)
extern void (*lynxProgressWindowTick) (ThreadWithProgressWindow&, uint32 stoppedForMs, double progress, const String& message);
}

#if JUCE_WINDOWS
 #include <windows.h>
 #include <tlhelp32.h>
 #include <intrin.h>
#endif
#if JUCE_LINUX || JUCE_BSD || JUCE_MAC
 #include <dlfcn.h>
#endif
#if JUCE_MAC
 #include <CoreFoundation/CoreFoundation.h>
#endif

namespace lynx
{
namespace
{
juce::Component::SafePointer<juce::Component>& mainWindow()
{
    static juce::Component::SafePointer<juce::Component> window;
    return window;
}
} // namespace

juce::Component* mainWindowComponent()
{
    return mainWindow().getComponent();
}

void* mainWindowHandle()
{
    auto* main = mainWindow().getComponent();
    return main != nullptr && main->getPeer() != nullptr ? main->getWindowHandle() : nullptr;
}

namespace
{
// Every time the main window comes to the front (a click in it, the drag image hiding at a drop...), JUCE moves it to
// the top of its list; the windows kept above it go back above it there (matchWindowOrderToScreen, issue #12)
struct OrderKeeper final : juce::ComponentListener
{
    void componentBroughtToFront (juce::Component&) override { matchWindowOrderToScreen(); }
};

OrderKeeper& orderKeeper()
{
    static OrderKeeper keeper;
    return keeper;
}
} // namespace

void setMainWindowForOwnership (juce::Component* window)
{
    if (auto* before = mainWindow().getComponent())
        before->removeComponentListener (&orderKeeper());
    mainWindow() = window;
    if (window != nullptr)
        window->addComponentListener (&orderKeeper());
}

void activateMainWindow()
{
    auto* main = mainWindow().getComponent();
    if (main == nullptr || ! main->isShowing())
        return;
    auto* top = main->getTopLevelComponent();
    if (auto* peer = top->getPeer(); peer != nullptr && ! peer->isMinimised())
        top->toFront (true);
}

double processCpuSeconds()
{
   #if JUCE_WINDOWS
    FILETIME created {}, exited {}, kernel {}, user {};
    if (GetProcessTimes (GetCurrentProcess(), &created, &exited, &kernel, &user))
        return (double) ((((std::uint64_t) kernel.dwHighDateTime << 32) | kernel.dwLowDateTime) + (((std::uint64_t) user.dwHighDateTime << 32) | user.dwLowDateTime)) * 1e-7;
    return 0.0;
   #else
    return (double) std::clock() / CLOCKS_PER_SEC;
   #endif
}

double threadCpuSeconds()
{
   #if JUCE_WINDOWS
    FILETIME created {}, exited {}, kernel {}, user {};
    if (GetThreadTimes (GetCurrentThread(), &created, &exited, &kernel, &user))
        return (double) ((((std::uint64_t) kernel.dwHighDateTime << 32) | kernel.dwLowDateTime) + (((std::uint64_t) user.dwHighDateTime << 32) | user.dwLowDateTime)) * 1e-7;
    return 0.0;
   #elif defined (CLOCK_THREAD_CPUTIME_ID)
    timespec t {};
    return clock_gettime (CLOCK_THREAD_CPUTIME_ID, &t) == 0 ? (double) t.tv_sec + (double) t.tv_nsec * 1e-9 : 0.0;
   #else
    return 0.0;
   #endif
}

std::vector<ThreadCpu> threadCpuList()
{
    std::vector<ThreadCpu> out;
   #if JUCE_WINDOWS
    using GetDescription = HRESULT (WINAPI*) (HANDLE, PWSTR*);
    static const auto getDescription = (GetDescription) (void*) GetProcAddress (GetModuleHandleW (L"kernel32.dll"), "GetThreadDescription");
    const auto snapshot = CreateToolhelp32Snapshot (TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        return out;
    THREADENTRY32 entry {};
    entry.dwSize = sizeof (entry);
    const auto self = GetCurrentProcessId();
    for (auto ok = Thread32First (snapshot, &entry); ok; ok = Thread32Next (snapshot, &entry))
    {
        if (entry.th32OwnerProcessID != self)
            continue;
        const auto thread = OpenThread (THREAD_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ThreadID);
        if (thread == nullptr)
            continue;
        ThreadCpu t;
        t.id = entry.th32ThreadID;
        FILETIME created {}, exited {}, kernel {}, user {};
        if (GetThreadTimes (thread, &created, &exited, &kernel, &user))
            t.seconds = (double) ((((std::uint64_t) kernel.dwHighDateTime << 32) | kernel.dwLowDateTime) + (((std::uint64_t) user.dwHighDateTime << 32) | user.dwLowDateTime)) * 1e-7;
        if (ULONG64 cycles = 0; QueryThreadCycleTime (thread, &cycles))
            t.cycles = (std::uint64_t) cycles;
        if (getDescription != nullptr)
        {
            PWSTR text = nullptr;
            if (SUCCEEDED (getDescription (thread, &text)) && text != nullptr)
            {
                t.name = juce::String (text).toStdString();
                LocalFree (text);
            }
        }
        CloseHandle (thread);
        out.push_back (std::move (t));
    }
    CloseHandle (snapshot);
   #endif
    return out;
}

int setThreadPriorities (const std::vector<std::string>& nameParts, bool messageThread, int priority)
{
    int changed = 0;
   #if JUCE_WINDOWS
    using GetDescription = HRESULT (WINAPI*) (HANDLE, PWSTR*);
    static const auto getDescription = (GetDescription) (void*) GetProcAddress (GetModuleHandleW (L"kernel32.dll"), "GetThreadDescription");
    const auto snapshot = CreateToolhelp32Snapshot (TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        return 0;
    THREADENTRY32 entry {};
    entry.dwSize = sizeof (entry);
    const auto self = GetCurrentProcessId(), me = GetCurrentThreadId();
    for (auto ok = Thread32First (snapshot, &entry); ok; ok = Thread32Next (snapshot, &entry))
    {
        if (entry.th32OwnerProcessID != self)
            continue;
        const auto thread = OpenThread (THREAD_QUERY_INFORMATION | THREAD_SET_LIMITED_INFORMATION, FALSE, entry.th32ThreadID);
        if (thread == nullptr)
            continue;
        auto wanted = messageThread && entry.th32ThreadID == me;
        // ("module:<name>": a thread that starts in that module, e.g. a graphics driver's own threads)
        for (const auto& part : nameParts)
            if (! wanted && part.rfind ("module:", 0) == 0)
            {
                using Query = LONG (WINAPI*) (HANDLE, int, void*, ULONG, ULONG*);
                static const auto query = reinterpret_cast<Query> (reinterpret_cast<void*> (GetProcAddress (GetModuleHandleW (L"ntdll.dll"), "NtQueryInformationThread")));
                void* start = nullptr;
                HMODULE module = nullptr;
                wchar_t path[MAX_PATH] = {};
                if (query != nullptr && query (thread, 9 /* ThreadQuerySetWin32StartAddress */, &start, sizeof (start), nullptr) >= 0
                    && GetModuleHandleExW (GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR) start, &module)
                    && GetModuleFileNameW (module, path, MAX_PATH) > 0)
                    wanted = juce::File (juce::String (path)).getFileName().containsIgnoreCase (juce::String (part.substr (7)));
            }
        if (! wanted && getDescription != nullptr)
        {
            PWSTR text = nullptr;
            if (SUCCEEDED (getDescription (thread, &text)) && text != nullptr)
            {
                const auto name = juce::String (text);
                LocalFree (text);
                for (const auto& part : nameParts)
                    wanted = wanted || name.contains (juce::String (part));
            }
        }
        if (wanted && SetThreadPriority (thread, priority))
            ++changed;
        CloseHandle (thread);
    }
    CloseHandle (snapshot);
   #else
    juce::ignoreUnused (nameParts, messageThread, priority);
   #endif
    return changed;
}

std::uint64_t processCpuCycles()
{
   #if JUCE_WINDOWS
    ULONG64 cycles = 0;
    return QueryProcessCycleTime (GetCurrentProcess(), &cycles) ? (std::uint64_t) cycles : 0;
   #else
    return 0;
   #endif
}

double cpuCyclesPerSecond()
{
   #if JUCE_WINDOWS
    // the cycle counts above run at the time-stamp counter's rate: measured against the performance counter over 50 ms
    static const double rate = [] {
        LARGE_INTEGER f {}, a {}, b {};
        QueryPerformanceFrequency (&f);
        QueryPerformanceCounter (&a);
        const auto t0 = __rdtsc();
        Sleep (50);
        const auto t1 = __rdtsc();
        QueryPerformanceCounter (&b);
        const auto seconds = (double) (b.QuadPart - a.QuadPart) / (double) f.QuadPart;
        return seconds > 0.0 ? (double) (t1 - t0) / seconds : 0.0;
    }();
    return rate;
   #else
    return 0.0;
   #endif
}

juce::TextEditor* firstTextField (juce::Component& dialog)
{
    juce::TextEditor* best = nullptr;
    juce::Point<int> bestAt;
    std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
        for (auto* child : c.getChildren())
        {
            if (! child->isVisible() || ! child->isEnabled())
                continue;
            if (auto* editor = dynamic_cast<juce::TextEditor*> (child); editor != nullptr && ! editor->isReadOnly() && editor->getWantsKeyboardFocus())
            {
                const auto at = dialog.getLocalPoint (editor, juce::Point<int>());
                if (best == nullptr || at.y < bestAt.y || (at.y == bestAt.y && at.x < bestAt.x))
                {
                    best = editor;
                    bestAt = at;
                }
                continue;
            }
            walk (*child);
        }
    };
    walk (dialog);
    return best;
}

namespace
{
struct DialogTextFocus final : juce::FocusChangeListener
{
    void globalFocusChanged (juce::Component* focused) override
    {
        if (focused == nullptr)
            return;
        auto* dialog = dynamic_cast<juce::AlertWindow*> (focused->getTopLevelComponent());
        if (dialog == nullptr || ! dialog->isShowing())
            return;
        auto& props = dialog->getProperties();
        static const juce::Identifier done ("lynxTextFocused");
        if (props.contains (done)) // only the dialog's first focus: Tab and clicks move it freely afterwards
            return;
        props.set (done, true);
        windowhints::checkFrame (*dialog, 0); // (issue #562: JUCE's own message boxes; LYNX's dialogs have looked already)
        if (dynamic_cast<juce::TextEditor*> (focused) != nullptr)
            return;
        if (auto* field = firstTextField (*dialog))
            field->grabKeyboardFocus(); // (AlertWindow's fields select all their text when focused)
    }
};

std::unique_ptr<DialogTextFocus>& dialogTextFocus()
{
    static std::unique_ptr<DialogTextFocus> listener;
    return listener;
}
} // namespace

void installDialogTextFocus()
{
    if (dialogTextFocus() != nullptr)
        return;
    dialogTextFocus() = std::make_unique<DialogTextFocus>();
    juce::Desktop::getInstance().addFocusChangeListener (dialogTextFocus().get());
}

void removeDialogTextFocus()
{
    if (dialogTextFocus() == nullptr)
        return;
    juce::Desktop::getInstance().removeFocusChangeListener (dialogTextFocus().get());
    dialogTextFocus() = nullptr;
}

juce::Image logoImage()
{
    return juce::ImageCache::getFromMemory (logo::png512, (int) sizeof (logo::png512));
}

juce::Image decodeLogoImage()
{
    return juce::ImageFileFormat::loadFrom (logo::png512, sizeof (logo::png512));
}

juce::Image logoSmallImage()
{
    return juce::ImageCache::getFromMemory (logo::pngSmall, (int) sizeof (logo::pngSmall));
}

juce::Image logoMarkImage()
{
    return juce::ImageCache::getFromMemory (logo::markPng512, (int) sizeof (logo::markPng512));
}

juce::Image logoMarkSmallImage()
{
    return juce::ImageCache::getFromMemory (logo::markSmall, (int) sizeof (logo::markSmall));
}

LogoDisc logoDisc()
{
    return { logo::discX, logo::discY, logo::discR };
}

juce::Image logoAt (int px)
{
    px = juce::jlimit (8, 512, px);
    static std::map<int, juce::Image> cache;
    static const bool registered = lynx::ui::registerImageCache ([] { cache.clear(); }); (void) registered;
    auto& img = cache[px];
    if (img.isNull())
    {
        img = px <= 32 ? logoSmallImage() : logoImage();
        while (img.getWidth() / 2 >= px)
            img = img.rescaled (img.getWidth() / 2, img.getHeight() / 2, juce::Graphics::highResamplingQuality);
        if (img.getWidth() != px)
            img = img.rescaled (px, px, juce::Graphics::highResamplingQuality);
    }
    return img;
}

void applyWindowChrome (juce::Component& window)
{
   #if JUCE_WINDOWS
    // dark native title bar (Windows 10 1809+), tinted with the LYNX background on Windows 11
    auto* hwnd = (HWND) window.getWindowHandle();
    if (hwnd == nullptr)
        return;

    using SetAttribute = HRESULT (WINAPI*) (HWND, DWORD, LPCVOID, DWORD);
    static const auto setAttribute = [] {
        auto* dwm = LoadLibraryW (L"dwmapi.dll");
        return dwm != nullptr ? (SetAttribute) (void*) GetProcAddress (dwm, "DwmSetWindowAttribute") : nullptr;
    }();

    if (setAttribute == nullptr)
        return;

    const BOOL dark = TRUE;
    if (FAILED (setAttribute (hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof (dark))))
        setAttribute (hwnd, 19 /* same attribute before Windows 10 20H1 */, &dark, sizeof (dark));

    auto colorRef = [] (juce::Colour c) { return (DWORD) (c.getRed() | (c.getGreen() << 8) | (c.getBlue() << 16)); };
    const auto caption = colorRef (theme::colour::bg1);
    const auto text = colorRef (theme::colour::textPrimary);
    const auto border = colorRef (theme::colour::border);
    setAttribute (hwnd, 35 /* DWMWA_CAPTION_COLOR */, &caption, sizeof (caption));
    setAttribute (hwnd, 36 /* DWMWA_TEXT_COLOR */, &text, sizeof (text));
    setAttribute (hwnd, 34 /* DWMWA_BORDER_COLOR */, &border, sizeof (border));
   #else
    juce::ignoreUnused (window);
   #endif
}

namespace
{
void applyOwnership (juce::Component& window)
{
    if (nativechild::isAttached (window)) // (round 190ev: a docked window is a child window; its parent is the main window)
        return;
    applyWindowChrome (window);

    if (auto* top = dynamic_cast<juce::TopLevelWindow*> (&window))
        if (auto* peer = top->getPeer())
        {
           #if JUCE_LINUX || JUCE_BSD
            // Round 190rd (perf 9, plugin / editor window open time): JUCE's X11 setIcon reads the icon pixel by pixel
            // (Image::getPixelAt, then a colour and a mask pixmap) and sends it as _NET_WM_ICON: the 512 px logo cost ~90 M
            // instructions (~25 ms) on every editor window opened, 90 % of a native editor's open. A 128 px icon (what a
            // task bar or a window switcher shows) is 16 times less, and a window keeps the one its native window got.
            // (round 190zy-C: "lynxIconLater": a plugin window opening loading gets it once its frame is on the screen,
            // applyWindowIconNow: the first icon of a session is ~8 ms, the logo decoded and scaled)
            const auto stamp = (juce::int64) (juce::pointer_sized_int) peer;
            if ((juce::int64) window.getProperties().getWithDefault ("lynxIconPeer", 0) != stamp && ! (bool) window.getProperties()["lynxIconLater"])
            {
                peer->setIcon (logoAt (128));
                window.getProperties().set ("lynxIconPeer", stamp);
            }
            // round 190xm (issue #499): transient for the main window, a dialog, its size limits (ui/WindowHints.h;
            // once per native window: a window shown through windowhints::prepare has them already)
            windowhints::markSecondaryWindow (window);
           #else
            peer->setIcon (logoImage());
           #endif
        }
   #if JUCE_WINDOWS
    auto* owner = mainWindow().getComponent();
    if (owner == nullptr || owner == &window || window.getWindowHandle() == nullptr || owner->getWindowHandle() == nullptr)
        return;
    // "owned" window: Windows keeps it above its owner and minimizes it along with it
    SetWindowLongPtrW ((HWND) window.getWindowHandle(), GWLP_HWNDPARENT, (LONG_PTR) owner->getWindowHandle());
   #endif
}

// JUCE recreates a window's native peer when its style changes (setResizable, setUsingNativeTitleBar...
// after it is on screen). The new native window has no owner, so it fell behind the main window
// (issue #4: the Audio editor opened behind LYNX). This re-applies the ownership to every new peer.
class OwnershipKeeper final : public juce::ComponentListener
{
public:
    explicit OwnershipKeeper (juce::Component& w) : window (&w) { w.addComponentListener (this); }
    ~OwnershipKeeper() override
    {
        if (window != nullptr)
            window->removeComponentListener (this);
    }

    void componentParentHierarchyChanged (juce::Component& c) override
    {
        if (c.getPeer() != nullptr) // (also called while the old peer is still there: harmless)
            applyOwnership (c);
    }

    // round 170h: an owned window that goes away while it is the active one (closed, hidden, deleted) gives the
    // activation back to the main window, not to whatever program Windows picks next (the shortcuts and Space did
    // nothing after closing a dialog until a click in LYNX). Windows that do it themselves first are not affected.
    void componentVisibilityChanged (juce::Component& c) override
    {
        if (! c.isVisible())
            if (auto* top = dynamic_cast<juce::TopLevelWindow*> (&c); top != nullptr && top->isActiveWindow())
                activateMainWindow();
    }

    void componentBeingDeleted (juce::Component& c) override;

    juce::Component* window;
};

std::map<juce::Component*, std::unique_ptr<OwnershipKeeper>>& keepers()
{
    static std::map<juce::Component*, std::unique_ptr<OwnershipKeeper>> all;
    return all;
}

void OwnershipKeeper::componentBeingDeleted (juce::Component& c)
{
   #if JUCE_WINDOWS
    // (deleted while still shown and active: hand the activation over before its native window goes)
    if (c.isVisible() && c.getPeer() != nullptr && GetForegroundWindow() == (HWND) c.getWindowHandle())
        activateMainWindow();
   #endif
    c.removeComponentListener (this);
    window = nullptr;
    keepers().erase (&c); // deletes this
}
} // namespace

bool isOwnedByMainWindow (juce::Component& window)
{
   #if JUCE_WINDOWS
    auto* owner = mainWindow().getComponent();
    return owner != nullptr && window.getWindowHandle() != nullptr && owner->getWindowHandle() != nullptr
           && GetWindow ((HWND) window.getWindowHandle(), GW_OWNER) == (HWND) owner->getWindowHandle();
   #else
    return keepers().count (&window) > 0;
   #endif
}

bool isAboveMainWindow (juce::Component& window)
{
   #if JUCE_WINDOWS
    auto* owner = mainWindow().getComponent();
    if (owner == nullptr || window.getWindowHandle() == nullptr || owner->getWindowHandle() == nullptr)
        return false;
    for (auto h = GetWindow ((HWND) window.getWindowHandle(), GW_HWNDNEXT); h != nullptr; h = GetWindow (h, GW_HWNDNEXT))
        if (h == (HWND) owner->getWindowHandle())
            return true;
    return false;
   #else
    return isOwnedByMainWindow (window);
   #endif
}

// Where a character key is on the keyboard, for the typing keyboard (FL's table goes by scan code)
#if JUCE_WINDOWS
namespace
{
// The scan code of the key that types `ch` in `layout` without Shift / AltGr; 0 for none
int scanCodeOfCharacter (int ch, HKL layout)
{
    for (const auto c : { (WCHAR) towlower ((wint_t) ch), (WCHAR) ch })
    {
        const auto vk = VkKeyScanExW (c, layout);
        if (vk == -1 || HIBYTE (vk) != 0) // (no such key, or only with Shift / Ctrl / Alt held)
            continue;
        const auto scanCode = (int) MapVirtualKeyExW ((UINT) LOBYTE (vk), MAPVK_VK_TO_VSC, layout);
        return scanCode > 0 && scanCode < 0x80 ? scanCode : 0;
    }
    return 0;
}
} // namespace

int scanCodeOfKeyCode (int juceKeyCode)
{
    // JUCE's code is MapVirtualKey (vk, MAPVK_VK_TO_CHAR) of the pressed key (upper case for letters). Back to the
    // key: the layout's virtual key for that character, then that key's scan code.
    if (juceKeyCode <= ' ' || juceKeyCode > 0xffff)
        return 0; // (Space, F-keys, arrows, the numpad: not character keys)
    return scanCodeOfCharacter (juceKeyCode, GetKeyboardLayout (0));
}
#elif JUCE_LINUX || JUCE_BSD
namespace
{
// Xlib, looked up at run time (JUCE loads it the same way and keeps its own headers to itself). A connection of its
// own, used for keyboard questions only and renewed every few seconds, so a keyboard map changed meanwhile is seen.
struct XKeyboard
{
    using OpenDisplay = void* (*) (const char*);
    using CloseDisplay = int (*) (void*);
    using DisplayKeycodes = int (*) (void*, int*, int*);
    using GetState = int (*) (void*, unsigned int, void*);
    using KeycodeToKeysym = unsigned long (*) (void*, unsigned char, int, int);

    XKeyboard()
    {
        if (auto* xlib = dlopen ("libX11.so.6", RTLD_LAZY | RTLD_LOCAL))
        {
            openDisplay = (OpenDisplay) dlsym (xlib, "XOpenDisplay");
            closeDisplay = (CloseDisplay) dlsym (xlib, "XCloseDisplay");
            displayKeycodes = (DisplayKeycodes) dlsym (xlib, "XDisplayKeycodes");
            getState = (GetState) dlsym (xlib, "XkbGetState");
            keycodeToKeysym = (KeycodeToKeysym) dlsym (xlib, "XkbKeycodeToKeysym");
        }
    }
    ~XKeyboard() { close(); }

    void close()
    {
        if (display != nullptr)
            closeDisplay (display);
        display = nullptr;
    }

    // The scan code (evdev's key code = Xlib's - 8; the typing block's are the PC scan codes) of the key whose
    // unshifted keysym in the layout in use (the active XKB group) is `keysym` or `otherKeysym`; 0 for none
    int scanCodeOf (unsigned long keysym, unsigned long otherKeysym)
    {
        if (openDisplay == nullptr || closeDisplay == nullptr || displayKeycodes == nullptr || getState == nullptr || keycodeToKeysym == nullptr)
            return 0;
        const auto now = std::time (nullptr);
        if (display != nullptr && now - opened > 2)
            close();
        if (display == nullptr)
        {
            display = openDisplay (nullptr);
            opened = now;
        }
        if (display == nullptr)
            return 0;
        alignas (16) unsigned char state[64] = {}; // XkbStateRec (18 bytes); its first field is the active group
        const auto group = getState (display, 0x100 /* XkbUseCoreKbd */, state) == 0 ? (int) state[0] : 0;
        int first = 8, last = 255;
        displayKeycodes (display, &first, &last);
        for (int keycode = std::max (first, 9); keycode <= std::min (last, 8 + 0x7f); ++keycode)
            if (const auto sym = keycodeToKeysym (display, (unsigned char) keycode, group, 0); sym != 0 && (sym == keysym || sym == otherKeysym))
                return keycode - 8;
        return 0;
    }

    OpenDisplay openDisplay = nullptr;
    CloseDisplay closeDisplay = nullptr;
    DisplayKeycodes displayKeycodes = nullptr;
    GetState getState = nullptr;
    KeycodeToKeysym keycodeToKeysym = nullptr;
    void* display = nullptr;
    std::time_t opened = 0;
};
} // namespace

int scanCodeOfKeyCode (int juceKeyCode)
{
    // JUCE's code is the character the key types. Back to the key: the key whose keysym is that character (Latin-1
    // keysyms are the characters; the others' are 0x01000000 + the code point, which leaves out alphabets that have
    // older keysyms of their own: those keys stay by character)
    if (juceKeyCode <= ' ' || juceKeyCode > 0x10ffff)
        return 0;
    static XKeyboard keyboard;
    const auto keysymOf = [] (int ch) { return (unsigned long) (ch < 0x100 ? ch : 0x01000000 + ch); };
    return keyboard.scanCodeOf (keysymOf ((int) juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) juceKeyCode)), keysymOf (juceKeyCode));
}
#elif JUCE_MAC
int scanCodeOfKeyCode (int juceKeyCode)
{
    // JUCE's code is the key's character without modifiers. Back to the key: the virtual key code (a place on the
    // keyboard: kVK_ANSI_*) whose character in the current layout is that one, asked from the Text Input Sources /
    // UCKeyTranslate. Those live in Carbon's HIToolbox, which LYNX does not link: looked up at run time, and when
    // anything is missing the answer is 0 (the typing keyboard then goes by character, as before).
    if (juceKeyCode <= ' ' || juceKeyCode > 0xffff)
        return 0;
    struct Api
    {
        using CopyLayout = void* (*)();
        using GetProperty = void* (*) (void*, CFStringRef);
        using KbdType = std::uint8_t (*)();
        using Translate = std::int32_t (*) (const void*, std::uint16_t, std::uint16_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t*,
                                            unsigned long, unsigned long*, std::uint16_t*);
        CopyLayout copyLayout = nullptr;
        GetProperty getProperty = nullptr;
        KbdType kbdType = nullptr;
        Translate translate = nullptr;
        CFStringRef* layoutDataKey = nullptr;
        Api()
        {
            if (auto* carbon = dlopen ("/System/Library/Frameworks/Carbon.framework/Carbon", RTLD_LAZY | RTLD_LOCAL))
            {
                copyLayout = (CopyLayout) dlsym (carbon, "TISCopyCurrentKeyboardLayoutInputSource");
                getProperty = (GetProperty) dlsym (carbon, "TISGetInputSourceProperty");
                kbdType = (KbdType) dlsym (carbon, "LMGetKbdType");
                translate = (Translate) dlsym (carbon, "UCKeyTranslate");
                layoutDataKey = (CFStringRef*) dlsym (carbon, "kTISPropertyUnicodeKeyLayoutData");
            }
        }
        bool ok() const { return copyLayout != nullptr && getProperty != nullptr && kbdType != nullptr && translate != nullptr && layoutDataKey != nullptr; }
    };
    static const Api api;
    if (! api.ok())
        return 0;
    // kVK_ANSI_* (0x00..0x32) -> PC scan code; 0: not a key of the typing block
    static const std::uint8_t scanOfVirtualKey[] = {
        0x1E, 0x1F, 0x20, 0x21, 0x23, 0x22, 0x2C, 0x2D, 0x2E, 0x2F, 0x00, 0x30, 0x10, 0x11, 0x12, 0x13, // A S D F H G Z X C V - B Q W E R
        0x15, 0x14, 0x02, 0x03, 0x04, 0x05, 0x07, 0x06, 0x0D, 0x0A, 0x08, 0x0C, 0x09, 0x0B, 0x1B, 0x18, // Y T 1 2 3 4 6 5 = 9 7 - 8 0 ] O
        0x16, 0x1A, 0x17, 0x19, 0x00, 0x26, 0x24, 0x28, 0x25, 0x27, 0x2B, 0x33, 0x35, 0x31, 0x32, 0x34, // U [ I P Ret L J ' K ; \ , / N M .
        0x00, 0x00, 0x29                                                                                // Tab Space `
    };
    auto* source = api.copyLayout();
    if (source == nullptr)
        return 0;
    int found = 0;
    if (const auto data = (CFDataRef) api.getProperty (source, *api.layoutDataKey); data != nullptr)
    {
        const auto wanted = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) juceKeyCode);
        for (std::uint16_t vk = 0; vk < (std::uint16_t) std::size (scanOfVirtualKey) && found == 0; ++vk)
        {
            std::uint32_t deadKeys = 0;
            unsigned long length = 0;
            std::uint16_t chars[4] = {};
            if (scanOfVirtualKey[vk] != 0
                && api.translate (CFDataGetBytePtr (data), vk, 0 /* kUCKeyActionDown */, 0, api.kbdType(), 1 /* kUCKeyTranslateNoDeadKeysMask */, &deadKeys,
                                  4, &length, chars) == 0
                && length == 1 && juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) chars[0]) == wanted)
                found = scanOfVirtualKey[vk];
        }
    }
    CFRelease ((CFTypeRef) source);
    return found;
}
#else
int scanCodeOfKeyCode (int)
{
    return 0;
}
#endif

void forceForegroundForTest (juce::Component& window)
{
   #if JUCE_WINDOWS
    // a process started in the background may not take the foreground: join the input of the foreground window's
    // thread for a moment (what UI automation tools do)
    auto* hwnd = (HWND) window.getWindowHandle();
    auto* foreground = GetForegroundWindow();
    if (hwnd == nullptr || foreground == hwnd)
        return;
    const auto theirs = GetWindowThreadProcessId (foreground, nullptr), ours = GetCurrentThreadId();
    AttachThreadInput (theirs, ours, TRUE);
    SetForegroundWindow (hwnd);
    SetFocus (hwnd);
    AttachThreadInput (theirs, ours, FALSE);
   #else
    window.toFront (true);
   #endif
}

namespace
{
int gpuSetting = -1; // −1 not read yet

void applyToPeer (juce::ComponentPeer& peer, bool gpu)
{
   #if JUCE_WINDOWS
    const auto engines = peer.getAvailableRenderingEngines();
    if (engines.size() < 2)
        return;
    const auto wanted = gpu ? engines.size() - 1 : 0; // JUCE 8: 0 = GDI ("Software Renderer"), last = Direct2D
    if (peer.getCurrentRenderingEngine() != wanted)
        peer.setCurrentRenderingEngine (wanted);
   #else
    (void) peer;
    (void) gpu;
   #endif
}

struct RenderingWatch final : juce::Timer
{
    void timerCallback() override
    {
        if (gpuRenderingEnabled())
            return; // (JUCE's default: nothing to change)
        for (int i = juce::ComponentPeer::getNumPeers(); --i >= 0;)
            if (auto* peer = juce::ComponentPeer::getPeer (i))
                applyToPeer (*peer, false);
    }
};
} // namespace

bool gpuRenderingEnabled()
{
    if (gpuSetting < 0)
        gpuSetting = safewrite::loadTextLatest (platform::settingsFile ("gpu-rendering.txt")).trim() == "0" ? 0 : 1;
    return gpuSetting != 0;
}

void setGpuRenderingEnabled (bool on)
{
    gpuSetting = on ? 1 : 0;
    safewrite::saveSetting (platform::settingsFile ("gpu-rendering.txt"), on ? "1" : "0");
    for (int i = juce::ComponentPeer::getNumPeers(); --i >= 0;)
        if (auto* peer = juce::ComponentPeer::getPeer (i))
        {
            applyToPeer (*peer, on && ! peer->getComponent().getProperties()["lynxGdi"]); // (plugin windows stay on GDI)
            peer->getComponent().repaint();
        }
}

void startRenderingWatch()
{
   #if JUCE_WINDOWS
    static RenderingWatch watch;
    watch.startTimer (500);
   #endif
}

void applyRenderingChoice (juce::Component& window)
{
    if (! gpuRenderingEnabled())
        if (auto* peer = window.getPeer())
            applyToPeer (*peer, false);
}

namespace
{
bool closeOnEscape (juce::Component* window);

std::function<bool (juce::Component&)> plainKeysAllowed;
std::function<bool (const juce::KeyPress&)> plainKeyHandler, plainKeyLeftHandler;

// The keys a hosted plugin's view leaves unused come back through JUCE's hosting components, which swallow them all
// after their key listeners ran
struct PluginLeftKeys final : juce::KeyListener
{
    bool keyPressed (const juce::KeyPress& key, juce::Component*) override
    {
        const auto mods = key.getModifiers();
        return plainKeyLeftHandler != nullptr && key.getKeyCode() != juce::KeyPress::escapeKey && ! mods.isCtrlDown() && ! mods.isAltDown()
               && plainKeyLeftHandler (key);
    }
};

struct SecondaryKeyForwarder final : juce::KeyListener
{
    std::function<bool (const juce::KeyPress&)> handler;

    bool keyPressed (const juce::KeyPress& key, juce::Component* window) override
    {
        if (window != nullptr && (bool) window->getProperties().getWithDefault ("lynxOwnKeys", false))
            return false;
        if (key == juce::KeyPress::escapeKey)
            return closeOnEscape (window);
        // a plain key a plugin's window got back: its view left it unused (issue #96). Plugins pass them up to their parent
        // window, which is this one, so nothing inside the window saw them.
        const auto mods = key.getModifiers();
        if (window != nullptr && (bool) window->getProperties().getWithDefault ("lynxPluginWindow", false) && plainKeyLeftHandler != nullptr
            && ! mods.isCtrlDown() && ! mods.isAltDown() && plainKeyLeftHandler (key))
            return true;
        if (handler == nullptr)
            return false;
        return handler (key);
    }
};

// FL closes the focused plugin / channel / tool window with Esc (round 170h, FL 2026 driven: a 808 HiHat channel
// window, Sawer, Fruity Parametric EQ 2). LYNX's own editors that use Esc (a text field, a selection) take it first;
// only an Esc nothing in the window used closes it. Async: the window may delete itself in closeButtonPressed.
bool closeOnEscape (juce::Component* window)
{
    if (! escclose::enabled()) // (issue #217, round 190ng: the switch that keeps windows open on Esc)
        return false;
    auto* doc = dynamic_cast<juce::DocumentWindow*> (window);
    if (doc == nullptr || ! doc->isVisible())
        return false;
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<juce::DocumentWindow> (doc)] {
        if (auto* w = safe.getComponent(); w != nullptr && w->isVisible())
            w->closeButtonPressed();
    });
    return true;
}

SecondaryKeyForwarder& keyForwarder()
{
    static SecondaryKeyForwarder forwarder;
    return forwarder;
}
} // namespace

#if JUCE_WINDOWS
// A hosted plugin's own view (VST3 / VST2 / CLAP) gets the keys itself: with the focus in its native child window the
// keys never reach JUCE, and with the focus on JUCE's wrapper the wrapper swallows them all. FL still runs its
// shortcuts there (Space plays), so a thread keyboard hook hands such a key to the main window's global actions when
// it is one, before the plugin sees it (round 165q / issue #12: Space did nothing over Pro-Q 4). Plain letters and
// digits stay the plugin's (its own keys and text fields) unless its FL-style option lets the host process them
// (round 181c, issue #96: the typing keyboard over a focused plugin), and everything typed into a native Edit control
// stays the plugin's either way.
namespace
{
int juceKeyCodeOf (WPARAM vk)
{
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9'))
        return (int) vk;
    if (vk >= VK_F1 && vk <= VK_F12)
        return juce::KeyPress::F1Key + (int) (vk - VK_F1);
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9)
        return juce::KeyPress::numberPad0 + (int) (vk - VK_NUMPAD0);
    switch (vk)
    {
        case VK_SPACE: return juce::KeyPress::spaceKey;
        case VK_RETURN: return juce::KeyPress::returnKey;
        case VK_TAB: return juce::KeyPress::tabKey;
        case VK_DELETE: return juce::KeyPress::deleteKey;
        case VK_BACK: return juce::KeyPress::backspaceKey;
        case VK_INSERT: return juce::KeyPress::insertKey;
        case VK_UP: return juce::KeyPress::upKey;
        case VK_DOWN: return juce::KeyPress::downKey;
        case VK_LEFT: return juce::KeyPress::leftKey;
        case VK_RIGHT: return juce::KeyPress::rightKey;
        case VK_HOME: return juce::KeyPress::homeKey;
        case VK_END: return juce::KeyPress::endKey;
        case VK_PRIOR: return juce::KeyPress::pageUpKey;
        case VK_NEXT: return juce::KeyPress::pageDownKey;
        case VK_ADD: return juce::KeyPress::numberPadAdd;
        case VK_SUBTRACT: return juce::KeyPress::numberPadSubtract;
        default: return 0;
    }
}

// The window holding the focus when it is in a hosted plugin's view inside one of LYNX's secondary windows (not the
// main window); nullptr otherwise
juce::Component* windowOfFocusedPluginView (bool* throughHostingWindow = nullptr)
{
    if (throughHostingWindow != nullptr)
        *throughHostingWindow = false;
    const auto focus = GetFocus();
    if (focus == nullptr)
        return nullptr;
    // the nearest LYNX window up from the focus: a secondary top-level window, or a docked plugin frame (a native child
    // of the main window, issue #116); the main window itself (its panels) is not a plugin view
    auto* main = mainWindow().getComponent();
    juce::Component* window = nullptr;
    HWND root = nullptr;
    for (auto h = focus; h != nullptr && h != GetDesktopWindow() && window == nullptr; h = GetAncestor (h, GA_PARENT))
        for (int i = 0; i < juce::ComponentPeer::getNumPeers(); ++i)
            if (auto* peer = juce::ComponentPeer::getPeer (i); peer != nullptr && peer->getNativeHandle() == (void*) h)
            {
                window = &peer->getComponent();
                root = h;
            }
    if (window == nullptr)
        return nullptr; // (not a LYNX window)
    if (window == main)
        return nullptr;
    const auto isPluginWindow = [] (const juce::Component& c) { return (bool) c.getProperties().getWithDefault ("lynxPluginWindow", false); };
    // Hotfix 0.1.31.2 (round 190ra): JUCE hosts a VST / VST3 view in a window of its own (the hosting component's
    // "Inner", a native child of the plugin window: LYNX's first window up from the plugin's view). The plugin window is
    // the nearest one above it that is a plugin window; a key a plugin window's option gives to the host first goes there.
    // Before, the hosting window stopped the search, so "LYNX first" never took a key from a VST / VST3 view.
    if (GetAncestor (root, GA_ROOT) != root && ! isPluginWindow (*window))
    {
        juce::Component* above = nullptr;
        for (auto h = GetAncestor (root, GA_PARENT); h != nullptr && h != GetDesktopWindow() && above == nullptr; h = GetAncestor (h, GA_PARENT))
            for (int i = 0; i < juce::ComponentPeer::getNumPeers(); ++i)
                if (auto* peer = juce::ComponentPeer::getPeer (i); peer != nullptr && peer->getNativeHandle() == (void*) h)
                    above = &peer->getComponent();
        if (above != nullptr && above != main && isPluginWindow (*above))
        {
            if (throughHostingWindow != nullptr)
                *throughHostingWindow = true;
            wchar_t cls[64] = {};
            GetClassNameW (focus, cls, 63);
            return juce::String (cls).containsIgnoreCase ("edit") ? nullptr : above;
        }
    }
    // a native child panel (the Channel rack, issue #116) is LYNX's own, not a plugin's view
    if (GetAncestor (root, GA_ROOT) != root && ! isPluginWindow (*window))
        return nullptr;
    if (focus != root)
    {
        // a native child: the plugin's view, unless it is a native text field
        wchar_t cls[64] = {};
        GetClassNameW (focus, cls, 63);
        const juce::String name (cls);
        return name.containsIgnoreCase ("edit") ? nullptr : window;
    }
    // JUCE's own focus: a hosted plugin's editor wrapper (it swallows every key)
    auto* focused = juce::Component::getCurrentlyFocusedComponent();
    auto* editor = focused != nullptr ? (dynamic_cast<juce::AudioProcessorEditor*> (focused) != nullptr ? dynamic_cast<juce::AudioProcessorEditor*> (focused)
                                                                                                      : focused->findParentComponentOfClass<juce::AudioProcessorEditor>())
                                      : nullptr;
    return editor != nullptr && dynamic_cast<juce::AudioPluginInstance*> (editor->getAudioProcessor()) != nullptr ? window : nullptr;
}

bool focusIsInPluginView()
{
    return windowOfFocusedPluginView() != nullptr;
}

HHOOK pluginKeyHook = nullptr;

// The key code JUCE gives a plain punctuation key (the typing keyboard's layouts use some); 0: not one
int punctuationKeyCode (WPARAM vk)
{
    if ((vk >= VK_OEM_1 && vk <= VK_OEM_3) || (vk >= VK_OEM_4 && vk <= VK_OEM_8))
        return (int) (MapVirtualKeyW ((UINT) vk, MAPVK_VK_TO_CHAR) & 0x7fffu);
    return 0;
}

int currentKeyMods()
{
    int mods = 0;
    if (GetKeyState (VK_CONTROL) & 0x8000) mods |= juce::ModifierKeys::ctrlModifier;
    if (GetKeyState (VK_SHIFT) & 0x8000) mods |= juce::ModifierKeys::shiftModifier;
    if (GetKeyState (VK_MENU) & 0x8000) mods |= juce::ModifierKeys::altModifier;
    return mods;
}

// A press of a plain key the plugin's option gives to the host
bool hostTakesPlainKey (WPARAM vk, juce::Component& window)
{
    if (plainKeyHandler == nullptr || plainKeysAllowed == nullptr)
        return false;
    const auto letterOrDigit = (vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9');
    const auto keyCode = letterOrDigit ? (int) vk : punctuationKeyCode (vk);
    const auto mods = currentKeyMods();
    if (keyCode == 0 || (mods & (juce::ModifierKeys::ctrlModifier | juce::ModifierKeys::altModifier)) != 0)
        return false;
    return plainKeysAllowed (window) && plainKeyHandler (juce::KeyPress (keyCode, juce::ModifierKeys (mods), 0));
}

// A press of a key that runs one of LYNX's global actions (Space plays, F-keys open the panels...); plain letters and
// digits stay the plugin's
bool hostTakesShortcut (WPARAM vk)
{
    if (keyForwarder().handler == nullptr || vk == VK_ESCAPE)
        return false;
    const auto keyCode = juceKeyCodeOf (vk);
    if (keyCode == 0)
        return false;
    const auto mods = currentKeyMods();
    const auto plainCharacter = ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9'))
                                && (mods & (juce::ModifierKeys::ctrlModifier | juce::ModifierKeys::altModifier)) == 0;
    return ! plainCharacter && keyForwarder().handler (juce::KeyPress (keyCode, juce::ModifierKeys (mods), 0));
}

// Which of the two took a press: its repeats go back to the same one
std::bitset<256> takenAsPlainKey;

bool hostTakesKey (WPARAM vk)
{
    bool hosted = false;
    auto* window = windowOfFocusedPluginView (&hosted);
    if (window == nullptr || vk >= 256)
        return false;
    takenAsPlainKey[vk] = hostTakesPlainKey (vk, *window);
    // (round 190ra: in a view JUCE hosts, only the plain keys the window's option gives to the host; shortcuts keep going
    // to the plugin first, as in 0.1.31.1, and come back to LYNX when it leaves them unused)
    return takenAsPlainKey[vk] || (! hosted && hostTakesShortcut (vk));
}

void hostKeyRepeats (WPARAM vk)
{
    // a held key repeats as over the main window (JUCE hands it keyPressed again; the typing piano's held notes
    // ignore it, a shortcut runs again)
    if (vk >= 256)
        return;
    if (takenAsPlainKey[vk])
    {
        const auto keyCode = (vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9') ? (int) vk : punctuationKeyCode (vk);
        if (plainKeyHandler != nullptr && keyCode != 0)
            plainKeyHandler (juce::KeyPress (keyCode, juce::ModifierKeys (currentKeyMods()), 0));
    }
    else if (const auto keyCode = juceKeyCodeOf (vk); keyCode != 0 && keyForwarder().handler != nullptr)
        keyForwarder().handler (juce::KeyPress (keyCode, juce::ModifierKeys (currentKeyMods()), 0));
}

HostKeyGate keyGate;

// A thread WH_GETMESSAGE hook (it was WH_KEYBOARD): it sees every keyboard message the thread takes from its queue,
// real keys and posted ones alike, so --plugwintest checks the same path without injected input. Only a message for
// the focused window counts: a key a plugin passes back up to its parent window is the plugin's answer, not a new press.
LRESULT CALLBACK pluginKeyProc (int code, WPARAM removal, LPARAM data)
{
    auto* msg = reinterpret_cast<MSG*> (data);
    if (code == HC_ACTION && removal == PM_REMOVE && msg != nullptr
        && (msg->message == WM_KEYDOWN || msg->message == WM_KEYUP || msg->message == WM_SYSKEYDOWN || msg->message == WM_SYSKEYUP)
        && msg->hwnd != nullptr && msg->hwnd == GetFocus())
    {
        const auto vk = msg->wParam;
        const auto down = msg->message == WM_KEYDOWN || msg->message == WM_SYSKEYDOWN;
        const auto repeat = (msg->lParam & (1 << 30)) != 0;
        if (keyGate.message ((std::size_t) vk, down, repeat, [vk] { return hostTakesKey (vk); }, [vk] { hostKeyRepeats (vk); }))
            msg->message = WM_NULL; // the host's: the plugin gets none of this press (no WM_CHAR either)
    }
    return CallNextHookEx (pluginKeyHook, code, removal, data);
}
} // namespace
#endif

std::vector<juce::Component::SafePointer<juce::Component>> takeWindowsOffScreen()
{
    std::vector<juce::Component::SafePointer<juce::Component>> taken;
    hideSandboxedEditors(); // (these belong to the plugins' own processes)
    for (int i = juce::ComponentPeer::getNumPeers(); --i >= 0;)
        if (auto* peer = juce::ComponentPeer::getPeer (i))
        {
            if (peer->getComponent().isVisible())
                taken.push_back (&peer->getComponent());
            peer->setVisible (false);
        }
   #if JUCE_LINUX || JUCE_BSD
    windowhints::x11::flush(); // (the X server hears of it now, not after what comes next)
   #endif
    return taken;
}

void putWindowsBack (const std::vector<juce::Component::SafePointer<juce::Component>>& taken)
{
    for (auto window = taken.rbegin(); window != taken.rend(); ++window)
        if (*window != nullptr && (*window)->isVisible())
            if (auto* peer = (*window)->getPeer())
                peer->setVisible (true);
}

// Round 192b: a quit while an export (or any other work with a progress box) runs. The engine went while its thread still
// rendered with it. Now that work is told to stop, as its Cancel does (cmake/LynxPatchJuce.cmake, fix 682), and `then` runs
// once it has ended; this thread keeps running meanwhile, because the export gives its plugins back on it.
namespace
{
ProgressEnd progressEnd;
bool quitting = false;
constexpr double stuckSeconds = 10.0;
// Round 192a: LYNX has been closed and nothing of the user's is left to write: a plugin that has been in one block of an export for half a second (a
// block takes milliseconds) is stuck, and gets a quarter of a second more. No longer: 0.1.35.1 was gone at the click too, but left half a file
constexpr double stuckAtQuitSeconds = 0.5;
constexpr double endStuckAfterMs = 250.0;
juce::Component::SafePointer<juce::AlertWindow> progressBox; // (the last one that ticked)
juce::int64 fileStillSince = 0; // (since when nothing has moved in the box of a file being written: progressWindowTick)
int failuresShown = 0;          // (sayWhatFailed)
int askAfterMs = 30000, askWithoutNameMs = 120000; // (progressBoxWaitsForTest)
constexpr int endAfterMs = 60000;

// ten times a second for every progress box, on the message thread; `stoppedForMs`: since its thread was told to stop (0: not)
void progressWindowTick (juce::ThreadWithProgressWindow& window, juce::uint32 stoppedForMs, double progress, const juce::String& message)
{
    const auto stuck = stuckExport (stuckSeconds);
    const auto& plugin = stuck.plugin; // (also when nothing is stopped: a save then doesn't ask it)
    auto* box = window.getAlertWindow();
    if (box == nullptr)
        return;
    progressBox = box;
    static const juce::Identifier unsaved ("lynxUnsaved"), ownText ("lynxOwnText");
    const auto say = [&window, box] (const juce::String& text) {
        box->getProperties().set (ownText, text);
        window.setStatusMessage (text);
    };
    const auto notSaved = box->getProperties()[unsaved].toString();
    // since when its bar and its line of text have stood still (a bar without steps always does; a line this function wrote is no sign of life)
    static const juce::Identifier barSeen ("lynxBar"), textSeen ("lynxText"), shownSince ("lynxShownSince"), cpuSeen ("lynxCpu");
    auto& seen = box->getProperties();
    const auto now = juce::Time::currentTimeMillis();
    const auto text = message == seen[ownText].toString() ? seen[textSeen].toString() : message;
    if (! seen.contains (shownSince) || ! juce::exactlyEqual ((double) seen[barSeen], progress) || text != seen[textSeen].toString())
    {
        seen.set (shownSince, now);
        seen.set (barSeen, progress);
        seen.set (textSeen, text);
    }
    if (const auto cpu = BoxWorker::cpuMs (window); cpu >= 0 && cpu - (juce::int64) seen.getWithDefault (cpuSeen, -1000) >= 10) // (nothing new to show, but it works)
    {
        seen.set (shownSince, now);
        seen.set (cpuSeen, (juce::int64) cpu);
    }
    const auto standsStill = now - (juce::int64) seen[shownSince] >= askAfterMs;
    static const juce::Identifier asked ("lynxAsked");
    // (a zipped loop package or a DAWproject file being written: its Cancel is taken between two steps, not while a drive does not answer.
    // So it is over the time as soon as nothing has moved in it for that long, clicked or not)
    // (a quit tells it to stop too, but is not the user's Cancel: the file is still written, also when LYNX stays after all)
    static const juce::Identifier byQuit ("lynxByQuit");
    const auto told = stoppedForMs != 0;
    if (told && quitting)
        seen.set (byQuit, true);
    if (told && ! seen.contains (byQuit))
        BoxWorker::cancel (window);
    if (BoxWorker::has (window))
    {
        fileStillSince = (juce::int64) seen[shownSince];
        static const juce::Identifier cancelStays ("lynxCancelStays");
        if (seen.contains (byQuit) && ! seen.contains (cancelStays) && ! seen.contains (asked)) // (told to stop already, so JUCE's click on it would say nothing new)
        {
            seen.set (cancelStays, true);
            box->getButton (0)->onClick = [&window] { BoxWorker::cancel (window); }; // (the box is the window's own: while it is there, so is the window)
        }
        if (seen.contains (byQuit) && ! seen.contains (asked) && ! standsStill)
        {
            if (quitting) // (below its own line, which goes on; here and now, or the line would come and go)
            {
                const auto both = text + "\n\n" + tr ("LYNX SHARE closes by itself as soon as the file is written.");
                say (both);
                box->setMessage (both);
                return;
            }
            stoppedForMs = 0;
        }
    }
    if (progressEnd.end != nullptr && (seen.contains (asked) || (BoxWorker::has (window) && standsStill)))
        stoppedForMs = std::max (stoppedForMs, (juce::uint32) askAfterMs);
    if (stoppedForMs < (juce::uint32) askAfterMs)
    {
        if (notSaved.isNotEmpty()) // (below the export's own line)
            say (text.isNotEmpty() ? text + "\n\n" + notSaved : notSaved);
        return;
    }
    const auto who = (plugin.isNotEmpty() ? tr ("{0} isn't answering, so this can't be stopped.", { plugin }) : stuck.withPlugins ? tr ("A plugin isn't answering, so this can't be stopped.") : tr ("This can't be stopped at the moment.")) + (notSaved.isNotEmpty() ? "\n\n" + notSaved : juce::String());
    if (quitting)
    {
        say (who + "\n\n" + tr ("LYNX SHARE closes by itself in a moment."));
        return;
    }
    static const juce::Identifier waitUntil ("lynxWaitUntil"), failure ("lynxFailure");
    auto& state = box->getProperties();
    // (an export that has not stopped after half a minute will not; other work, packing files or scanning plugins, may only be slow as long as its box
    // shows that it goes on: then the offer comes later)
    const auto offers = progressEnd.end != nullptr && (plugin.isNotEmpty() || stuck.running || standsStill || stoppedForMs >= (juce::uint32) askWithoutNameMs);
    if (! state.contains (asked) && offers)
    {
        state.set (asked, true);
        const juce::Component::SafePointer<juce::AlertWindow> safe (box);
        if (box->getNumButtons() == 0)
            box->addButton ({}, 0);
        auto* quit = box->getButton (0); // (it was Cancel, which has done all it can; not clicked yet, it moves to the end)
        quit->setButtonText (tr ("Save a copy and quit"));
        quit->clearShortcuts();
        quit->onClick = [safe, &window] { // (the box is the window's own: while it is there, so is the window)
            if (safe == nullptr || ! window.isThreadRunning()) // (it has just ended after all: the box goes in a moment, nothing is lost)
                return;
            juce::String error;
            if (progressEnd.saveCopy == nullptr || progressEnd.saveCopy (error, stuckExport (stuckSeconds).plugin))
                progressEnd.end (stuckExport (stuckSeconds).plugin);
            else if (safe != nullptr)
                safe->getProperties().set (failure, error);
        };
        box->addButton (tr ("Keep waiting"), 1, juce::KeyPress (juce::KeyPress::returnKey), juce::KeyPress (juce::KeyPress::escapeKey));
        auto* keep = box->getButton (1);
        keep->onClick = [safe] {
            if (safe == nullptr)
                return;
            safe->getProperties().set (waitUntil, juce::Time::currentTimeMillis() + askAfterMs);
            safe->getProperties().remove (failure);
            safe->getButton (1)->setEnabled (false);
        };
        if (! told)
            box->addButton (tr ("Cancel"), 2);
        keep->grabKeyboardFocus();
        crashguard::note ("an export does not stop" + (plugin.isNotEmpty() ? ": " + plugin.toStdString() + " is still in its block" : std::string()));
    }
    const auto waits = (juce::int64) state.getWithDefault (waitUntil, 0) > juce::Time::currentTimeMillis();
    if (! state.contains (asked))
    {
        say (who);
        return;
    }
    if (auto* cancel = box->getButton (2); cancel != nullptr && told) // (the box is there again after the click: the file goes as soon as the drive answers)
        cancel->setEnabled (false);
    if (auto* keep = box->getButton (1); keep != nullptr && ! waits && ! keep->isEnabled())
    {
        keep->setEnabled (true);
        keep->grabKeyboardFocus();
    }
    if (const auto error = state[failure].toString(); error.isNotEmpty())
        say (tr ("Could not save: see the reason below, then try again") + "\n\n" + error);
    else if (waits)
        say (plugin.isNotEmpty() ? tr ("Waiting for {0}...", { plugin }) : tr ("Waiting..."));
    else
        say (who + "\n\n" + tr ("You can keep waiting, or save a copy of the project and quit. The copy has the plugin settings LYNX SHARE read last; the next start offers to open it."));
}
} // namespace

void progressBoxWaitsForTest (int askMs, int withoutNameMs)
{
    askAfterMs = askMs;
    askWithoutNameMs = withoutNameMs;
}

void watchProgressWindows (ProgressEnd how)
{
    progressEnd = std::move (how);
    juce::lynxProgressWindowTick = progressWindowTick;
}

bool sayInProgressBox (const juce::String& whyNotSaved, std::function<void()> later)
{
    if (progressBox == nullptr || ! progressBox->isVisible())
        return false;
    auto& state = progressBox->getProperties();
    if (whyNotSaved.isEmpty())
        return state.remove ("lynxUnsaved");
    if (progressEnd.back)
        progressEnd.back(); // (round 192a: a quit had taken it off the screen)
    state.set ("lynxUnsaved", whyNotSaved);
    for (auto* window : { mainWindow().getComponent(), (juce::Component*) progressBox.getComponent() }) // ("Render minimized": it has to be seen)
        if (auto* peer = window != nullptr ? window->getPeer() : nullptr; peer != nullptr && peer->isMinimised())
            peer->setMinimised (false);
    progressBox->toFront (true);
    if (later)
    {
        struct Wait
        {
            static void look (std::function<void()> then)
            {
                juce::Timer::callAfterDelay (200, [then = std::move (then)]() mutable {
                    if (progressBox != nullptr && progressBox->isVisible())
                        look (std::move (then));
                    else
                        then();
                });
            }
        };
        Wait::look (std::move (later));
    }
    return true;
}

bool writesAFile() { return BoxWorker::any(); }

void sayWhatFailed (const juce::String& title, const juce::String& text, juce::Component* parent)
{
    ++failuresShown;
    if (progressEnd.back)
        progressEnd.back(); // (round 192a: a quit had taken LYNX off the screen)
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, title, text, {}, parent, juce::ModalCallbackFunction::create ([] (int) { --failuresShown; }));
}

void stopProgressWindowsThen (std::function<void()> then, double waitedMs, double lookedMs)
{
    // (round 192a: by the clock. It was counted, 50 ms for each look, but these come later than that: on a Mac every 78 ms, and the minute
    // took 94 s, 6 of 6 times. A PC that slept in between is not a minute older for it: 1 s for one look at most)
    const auto now = juce::Time::getMillisecondCounterHiRes();
    if (lookedMs > 0.0)
        waitedMs += juce::jlimit (0.0, 1000.0, now - lookedMs);
    static double beganMs = 0.0;
    if (lookedMs <= 0.0)
        beganMs = now;
    const auto sinceMs = now - beganMs; // (since LYNX was closed; waitedMs may go back: a file that is being written)
    static bool minuteUp = false; // (round 192a: two may wait at once, the quit itself and the save it waits for: one of them ends LYNX or says why not)
    if (lookedMs <= 0.0)
        minuteUp = false;
    quitting = juce::lynxStopProgressWindows() > 0;
    const auto writes = writesAFile();
    // round 192a: the user has closed LYNX: an export that has been told to stop is waited for with nothing on the screen. Not while a file
    // is still being written to its end: LYNX must not look closed before that is whole
    static bool left = false; // (once for each quit: a LYNX that came back stays)
    if (lookedMs <= 0.0)
        left = false;
    if (quitting && ! writes && ! left && progressEnd.away)
    {
        left = true;
        progressEnd.away();
    }
    // (a file that is still being written gets its time: the minute is one in which nothing moves)
    if (writes)
        waitedMs = std::clamp ((double) (juce::Time::currentTimeMillis() - fileStillSince), 0.0, waitedMs);
    const auto stuckNow = quitting && ! writes && progressEnd.end != nullptr && ! (progressEnd.saving && progressEnd.saving()) ? stuckExport (stuckAtQuitSeconds).plugin : juce::String();
    if (! quitting && failuresShown > 0) // (it is read first)
        juce::Timer::callAfterDelay (50, [then = std::move (then), now] { stopProgressWindowsThen (then, 0.0, now); });
    else if (! quitting)
        then();
    else if ((waitedMs >= endAfterMs && progressEnd.end != nullptr) || (stuckNow.isNotEmpty() && sinceMs >= endStuckAfterMs))
    {
        if (! std::exchange (minuteUp, true))
            progressEnd.end (stuckNow.isNotEmpty() ? stuckNow : stuckExport (stuckSeconds).plugin);
        quitting = false; // (round 192a: it came back, so LYNX stays: the project is nowhere on the disk. The box offers "Save a copy and quit")
    }
    else
        juce::Timer::callAfterDelay (50, [then = std::move (then), waitedMs, now] { stopProgressWindowsThen (then, waitedMs, now); });
}

void closeModalWindows()
{
    // Round 190xd (UI monkey under ASan, seed 3212: "attempting free on address which was not malloc()-ed" at quit, the
    // heap corruption of seeds 3212 / 3213 / 3214 / 3201): JUCE's built-in file chooser (FileChooser::NonNative, used
    // when no system dialog exists) puts its dialog box in the modal stack with deleteWhenDismissed, although the box is
    // a member of the chooser. JUCE's own dismissal is the manager's update: it runs the box's callback, which ends the
    // chooser (the box's deletion clears that flag), before it deletes anything. At quit that update never comes (JUCE
    // posts no message once the quit is posted: a dismissed component stays in the stack), so deleting the manager
    // deleted the member. So here the boxes still up are dismissed and the manager's update runs now, directly (a box
    // dismissed within a second of opening can open the built-in one again: up to 4 rounds); then the manager goes.
    if (auto* manager = juce::ModalComponentManager::getInstanceWithoutCreating())
    {
        auto* updates = (juce::AsyncUpdater*) manager; // (a private base of the manager, hence the C cast)
        for (int round = 0; round < 4; ++round)
        {
            updates->handleAsyncUpdate(); // (removes the dismissed components after their callbacks; nothing else)
            bool dismissed = false;
            for (int i = manager->getNumModalComponents(); --i >= 0;)
                if (auto* box = dynamic_cast<juce::FileChooserDialogBox*> (manager->getModalComponent (i)))
                {
                    box->exitModalState (0);
                    dismissed = true;
                }
            if (! dismissed)
                break;
        }
        updates->handleAsyncUpdate();
        updates->cancelPendingUpdate();
    }
    juce::ModalComponentManager::deleteInstance();
}

bool modalDialogOpen()
{
    return juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0;
}

void setSecondaryWindowKeyHandler (std::function<bool (const juce::KeyPress&)> handler)
{
    keyForwarder().handler = std::move (handler);
   #if JUCE_WINDOWS
    if (keyForwarder().handler != nullptr && pluginKeyHook == nullptr)
        pluginKeyHook = SetWindowsHookExW (WH_GETMESSAGE, pluginKeyProc, nullptr, GetCurrentThreadId());
    else if (keyForwarder().handler == nullptr && pluginKeyHook != nullptr)
    {
        UnhookWindowsHookEx (pluginKeyHook);
        pluginKeyHook = nullptr;
    }
   #endif
}

bool runSecondaryWindowKey (const juce::KeyPress& key)
{
    return keyForwarder().handler != nullptr && keyForwarder().handler (key);
}

void setPluginViewPlainKeyHandler (std::function<bool (juce::Component&)> allows, std::function<bool (const juce::KeyPress&)> first,
                                   std::function<bool (const juce::KeyPress&)> left)
{
    plainKeysAllowed = std::move (allows);
    plainKeyHandler = std::move (first);
    plainKeyLeftHandler = std::move (left);
}

bool postKeyToPluginViewForTest (juce::Component& window, int vk)
{
   #if JUCE_WINDOWS
    auto view = static_cast<HWND> (window.getWindowHandle());
    if (view == nullptr)
        return false;
    for (auto child = GetWindow (view, GW_CHILD); child != nullptr;)
    {
        while (child != nullptr && ! IsWindowVisible (child))
            child = GetWindow (child, GW_HWNDNEXT);
        if (child == nullptr)
            break;
        view = child;
        child = GetWindow (child, GW_CHILD);
    }
    SetFocus (view);
    const auto scan = (LPARAM) (MapVirtualKeyW ((UINT) vk, MAPVK_VK_TO_VSC) << 16);
    PostMessageW (view, WM_KEYDOWN, (WPARAM) vk, 1 | scan);
    PostMessageW (view, WM_KEYUP, (WPARAM) vk, 1 | scan | (1u << 30) | (1u << 31));
    return true;
   #else
    juce::ignoreUnused (window, vk);
    return false;
   #endif
}

bool systemFocusInPluginView()
{
   #if JUCE_WINDOWS
    return windowOfFocusedPluginView() != nullptr;
   #else
    return false;
   #endif
}

juce::String focusedPluginViewForTest()
{
   #if JUCE_WINDOWS
    auto* w = windowOfFocusedPluginView();
    return w == nullptr ? juce::String ("none") : w->getName() + " [" + juce::String (typeid (*w).name()) + "]";
   #else
    return {};
   #endif
}

void listenForKeysPluginLeaves (juce::Component& pluginEditor)
{
    static PluginLeftKeys listener;
    pluginEditor.addKeyListener (&listener); // (JUCE adds it once)
    for (auto* child : pluginEditor.getChildren())
        listenForKeysPluginLeaves (*child);
}

namespace
{
std::function<void (int, int)> linkedFocusHandler;

struct LinkedFocusListener final : juce::FocusChangeListener
{
    juce::Component::SafePointer<juce::Component> last;
    void globalFocusChanged (juce::Component* focused) override
    {
        if (auto* top = editorWindowOf (focused)) // (round 190jy: an editor drawn by the main window is a window too)
            linkedWindowFocused (*top);
    }
};

LinkedFocusListener& linkedFocusListener()
{
    static LinkedFocusListener listener;
    return listener;
}
} // namespace

void markLinkedWindow (juce::Component& window, int channel, int insert)
{
    window.getProperties().set ("lynxLinkChannel", channel);
    window.getProperties().set ("lynxLinkInsert", insert);
}

void setLinkedWindowFocusHandler (std::function<void (int, int)> handler)
{
    linkedFocusHandler = std::move (handler);
    if (linkedFocusHandler != nullptr)
        juce::Desktop::getInstance().addFocusChangeListener (&linkedFocusListener());
    else
        juce::Desktop::getInstance().removeFocusChangeListener (&linkedFocusListener());
}

void linkedWindowFocused (juce::Component& window)
{
    auto& listener = linkedFocusListener();
    if (! window.getProperties().contains ("lynxLinkInsert"))
    {
        listener.last = nullptr; // (another window: coming back to this one is a new focus)
        return;
    }
    if (linkedFocusHandler == nullptr)
        return;
    if (listener.last.getComponent() == &window) // (the same window again: a click inside it, not a new focus)
        return;
    listener.last = &window;
    linkedFocusHandler ((int) window.getProperties()["lynxLinkChannel"], (int) window.getProperties()["lynxLinkInsert"]);
}

void forwardUnusedPluginKeys (juce::Component& window)
{
    window.addKeyListener (&keyForwarder()); // (JUCE adds it once)
}

void applyWindowIconNow (juce::Component& window)
{
    if (! window.getProperties().contains ("lynxIconLater"))
        return;
    window.getProperties().remove ("lynxIconLater");
   #if JUCE_LINUX || JUCE_BSD
    if (auto* top = dynamic_cast<juce::TopLevelWindow*> (&window); top != nullptr && ! nativechild::isAttached (window))
        if (auto* peer = top->getPeer())
            if (const auto stamp = (juce::int64) (juce::pointer_sized_int) peer;
                (juce::int64) window.getProperties().getWithDefault ("lynxIconPeer", 0) != stamp)
            {
                peer->setIcon (logoAt (128));
                window.getProperties().set ("lynxIconPeer", stamp);
            }
   #endif
}

void keepAboveMainWindow (juce::Component& window)
{
    window.addKeyListener (&keyForwarder()); // (JUCE adds it once)
    applyRenderingChoice (window);
    if (nativechild::isAttached (window)) // (round 190ev: docked in the main window, not owned by it)
        return;
    auto& all = keepers();
    auto& keeper = all[&window];
    if (keeper == nullptr)
    {
        keeper = std::make_unique<OwnershipKeeper> (window);
        fitWindowOnScreen (window);
    }
    applyOwnership (window);
}

namespace
{
bool proportionOn = true;
}
void setKeepsProportionForTest (bool on) { proportionOn = on; }
bool keepsProportionNow() noexcept { return proportionOn; }

juce::Point<int> sizeWithin (juce::Component& window, juce::Point<int> size, juce::Point<int> room, bool kept)
{
    const juce::Point<int> cut (juce::jmin (size.x, room.x), juce::jmin (size.y, room.y));
    const auto* keeps = dynamic_cast<KeepsProportion*> (&window);
    if (keeps == nullptr || ! proportionOn)
        return cut;
    const auto page = keeps->proportionPage();
    auto* resizable = dynamic_cast<juce::ResizableWindow*> (&window);
    if (cut == size && ! (kept && page.always))
    {
        const auto* limits = kept && resizable != nullptr ? resizable->getConstrainer() : nullptr;
        return limits == nullptr ? cut : juce::Point<int> (juce::jmax (cut.x, juce::jmin (limits->getMinimumWidth(), room.x)), juce::jmax (cut.y, juce::jmin (limits->getMinimumHeight(), room.y)));
    }
    juce::BorderSize<int> border;
    if (resizable != nullptr)
        border = resizable->getContentComponentBorder();
    const auto besideX = border.getLeftAndRight(), besideY = border.getTopAndBottom() + page.fixedHeight;
    if (page.width <= 0 || page.height <= 0)
        return cut;
    const auto factorIn = [&] (juce::Point<int> s) { return juce::jmin ((s.x - besideX) / (double) page.width, (s.y - besideY) / (double) page.height); };
    auto factor = factorIn (cut);
    if (kept && page.most > 0.0)
        factor = juce::jmin (juce::jlimit (page.least, page.most, factor), factorIn (room));
    if (factor <= 0.0)
        return cut;
    const juce::Point<int> fitted (juce::jmin (room.x, juce::roundToInt (page.width * factor) + besideX), juce::jmin (room.y, juce::roundToInt (page.height * factor) + besideY));
    return cut == size && std::abs (size.x - fitted.x) <= 2 && std::abs (size.y - fitted.y) <= 2 ? size : fitted; // (a rounding of the kept size)
}

namespace
{
const juce::Identifier wantedWidth ("lynxWantedWidth"), wantedHeight ("lynxWantedHeight"), fittedWidth ("lynxFittedWidth"), fittedHeight ("lynxFittedHeight");
}

ShownPage shownPage (const juce::Component& window)
{
    const auto* keeps = dynamic_cast<const KeepsProportion*> (&window);
    if (keeps == nullptr)
        return {};
    const auto page = keeps->proportionPage();
    if (page.width <= 0 || page.height <= 0)
        return {};
    juce::BorderSize<int> border;
    if (auto* resizable = dynamic_cast<const juce::ResizableWindow*> (&window))
        border = resizable->getContentComponentBorder();
    return { { page.width, page.height }, { border.getLeftAndRight(), border.getTopAndBottom() + page.fixedHeight }, page.kind };
}

juce::Point<int> wantedSize (const juce::Component& window)
{
    const auto& p = window.getProperties();
    const juce::Point<int> now (window.getWidth(), window.getHeight());
    // (a window manager may round by a pixel or two)
    if (! p.contains (wantedWidth) || std::abs ((int) p[fittedWidth] - now.x) > 2 || std::abs ((int) p[fittedHeight] - now.y) > 2)
        return now;
    return { (int) p[wantedWidth], (int) p[wantedHeight] };
}

void noteFitted (juce::Component& window, juce::Point<int> wanted, juce::Point<int> fitted)
{
    auto& p = window.getProperties();
    if (wanted == fitted || ! proportionOn)
    {
        for (const auto& name : { wantedWidth, wantedHeight, fittedWidth, fittedHeight })
            p.remove (name);
        return;
    }
    p.set (wantedWidth, wanted.x);
    p.set (wantedHeight, wanted.y);
    p.set (fittedWidth, fitted.x);
    p.set (fittedHeight, fitted.y);
}

void fitWindowOnScreen (juce::Component& window)
{
    if (! window.isOnDesktop() || ! window.isVisible() || nativechild::isAttached (window)) // (docked: placed in the workspace)
        return;
    auto* resizable = dynamic_cast<juce::ResizableWindow*> (&window);
    if (resizable != nullptr && (resizable->isFullScreen() || resizable->isMinimised()))
        return;

    juce::BorderSize<int> frame;
    if (auto* peer = window.getPeer())
        if (const auto size = peer->getFrameSizeIfPresent())
            frame = *size;

    const auto bounds = window.getBounds();
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    const auto* display = displays.getDisplayForRect (frame.addedTo (bounds));
    if (display == nullptr)
        display = displays.getPrimaryDisplay();
    if (display == nullptr)
        return;
    const auto area = display->userArea;

    auto content = bounds;
    if (resizable != nullptr && resizable->isResizable())
    {
        const auto keeps = proportionOn && dynamic_cast<KeepsProportion*> (&window) != nullptr;
        const juce::Point<int> now (content.getWidth(), content.getHeight()), wanted = keeps ? wantedSize (window) : now;
        auto [w, h] = sizeWithin (window, wanted, { area.getWidth() - frame.getLeftAndRight(), area.getHeight() - frame.getTopAndBottom() }, wanted != now);
        if (auto* limits = resizable->getConstrainer())
        {
            w = juce::jmax (w, limits->getMinimumWidth());
            h = juce::jmax (h, limits->getMinimumHeight());
        }
        content.setSize (juce::jmax (1, w), juce::jmax (1, h));
        if (keeps)
            noteFitted (window, wanted, { content.getWidth(), content.getHeight() });
    }
    const auto outer = frame.addedTo (content);
    const auto placed = windowfit::place ({ outer.getX(), outer.getY(), outer.getWidth(), outer.getHeight() },
                                          { area.getX(), area.getY(), area.getWidth(), area.getHeight() });
    content.setPosition (placed.x + frame.getLeft(), placed.y + frame.getTop());
    if (content != bounds)
        window.setBounds (content);
}

void fitAllWindowsOnScreen()
{
    auto& desktop = juce::Desktop::getInstance();
    for (int i = desktop.getNumComponents(); --i >= 0;)
        if (auto* window = dynamic_cast<juce::ResizableWindow*> (desktop.getComponent (i)))
            fitWindowOnScreen (*window);
}
namespace
{
// the usable screen of the main window (or the primary one), in logical pixels
juce::Rectangle<int> usableScreen()
{
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    const juce::Displays::Display* display = nullptr;
    if (auto* main = juce::TopLevelWindow::getActiveTopLevelWindow())
        display = displays.getDisplayForRect (main->getScreenBounds());
    if (display == nullptr)
        display = displays.getPrimaryDisplay();
    return display != nullptr ? display->userArea : juce::Rectangle<int> (0, 0, 1280, 720);
}

// a window's frame (title bar and borders, logical px): this window's own once it is on the screen, else another
// LYNX window's (the same window manager draws them), else a typical native title bar
juce::BorderSize<int> windowFrame (juce::Component* window)
{
    auto frameOf = [] (juce::Component* c) -> std::optional<juce::BorderSize<int>> {
        if (c != nullptr)
            if (auto* peer = c->getPeer())
                if (const auto f = peer->getFrameSizeIfPresent(); f && f->getTop() > 0)
                    return *f;
        return std::nullopt;
    };
    if (const auto own = frameOf (window))
        return *own;
    for (int i = 0; i < juce::TopLevelWindow::getNumTopLevelWindows(); ++i)
        if (const auto other = frameOf (juce::TopLevelWindow::getTopLevelWindow (i)))
            return *other;
    return { 32, 8, 8, 8 };
}

class ScrollingContent final : public juce::Component,
                               private juce::ComponentListener
{
public:
    explicit ScrollingContent (std::unique_ptr<juce::Component> c) : content (c.release())
    {
        natural = { content->getWidth(), content->getHeight() };
        setName (content->getName());
        viewport.setViewedComponent (content, true); // (the viewport deletes it)
        viewport.setScrollBarThickness (12);
        addAndMakeVisible (viewport);
        content->addComponentListener (this);
        fit();
    }

    ~ScrollingContent() override
    {
        if (content != nullptr)
            content->removeComponentListener (this);
    }

    void resized() override
    {
        viewport.setBounds (getLocalBounds());
        stretchContent();
    }

    // on the screen: fitted again with the window's real frame, and the window placed so it is all on the screen
    void parentHierarchyChanged() override
    {
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<ScrollingContent> (this)] {
            if (safe != nullptr && safe->getPeer() != nullptr)
                safe->fit();
        });
    }

    void fit()
    {
        if (content == nullptr)
            return;
        const auto area = usableScreen();
        auto* window = getTopLevelComponent() != this ? getTopLevelComponent() : nullptr;
        const auto frame = windowFrame (window);
        const auto f = windowfit::scrollFit (natural.x, natural.y, area.getWidth(), area.getHeight(), frame.getLeftAndRight(),
                                             frame.getTopAndBottom(), viewport.getScrollBarThickness());
        viewport.setScrollBarsShown (f.scrollsV, f.scrollsH);
        setSize (f.w, f.h);
        stretchContent();
        if (window != nullptr && window->isOnDesktop())
            fitWindowOnScreen (*window);
    }

private:
    void componentMovedOrResized (juce::Component&, bool, bool wasResized) override
    {
        if (! wasResized || stretching)
            return;
        natural = { content->getWidth(), content->getHeight() };
        fit(); // (the window follows its content's size)
    }

    // Issue #499 (round 190xm): a window made wider or taller than its content (by hand, or by a tiling window manager
    // such as Hyprland or i3) showed the content at its own size and an empty bar beside it: the Chord progression tool,
    // the tallest of the piano roll's tools, scrolls on a screen under about 800 px, the others do not and stretch. The
    // content now takes the viewport's room beyond its own size as an unscrolled window's content does; smaller, it
    // keeps its own size and scrolls as before
    void stretchContent()
    {
        if (content == nullptr)
            return;
        const juce::ScopedValueSetter<bool> ours (stretching, true);
        const auto w = juce::jmax (natural.x, viewport.getMaximumVisibleWidth());
        const auto h = juce::jmax (natural.y, viewport.getMaximumVisibleHeight());
        content->setSize (w, h);
        // (the scroll bars follow the new size: one that is no longer needed goes, and the room it took goes to the content)
        content->setSize (juce::jmax (natural.x, viewport.getMaximumVisibleWidth()), juce::jmax (natural.y, viewport.getMaximumVisibleHeight()));
    }

    juce::Component::SafePointer<juce::Component> content;
    juce::Viewport viewport;
    juce::Point<int> natural; // the content's own size (the size it asked for)
    bool stretching = false;
};
} // namespace

int contentHeightOnScreen()
{
    return usableScreen().getHeight() - windowFrame (nullptr).getTopAndBottom();
}

std::unique_ptr<juce::Component> fitContentToScreen (std::unique_ptr<juce::Component> content)
{
    if (content == nullptr)
        return content;
    const auto area = usableScreen();
    const auto frame = windowFrame (nullptr);
    const auto f = windowfit::scrollFit (content->getWidth(), content->getHeight(), area.getWidth(), area.getHeight(), frame.getLeftAndRight(),
                                         frame.getTopAndBottom(), 12);
    if (! f.scrolls())
        return content;
    return std::make_unique<ScrollingContent> (std::move (content));
}

namespace
{
int& windowOrderDepth() noexcept
{
    static int depth = 0;
    return depth;
}

int& windowOrderTrips() noexcept
{
    static int trips = 0;
    return trips;
}

// The crash guard's breadcrumb (sessions/session-<pid>.txt) when the order keeper refuses to run: a crash report with
// it shows a window-order loop was being held off. Rate-limited (a modal dialog makes every bring-to-front of the main
// window refuse; the steps are written synchronously).
void noteWindowOrderRefused (const char* why)
{
    ++windowOrderTrips();
    static double lastMs = -1.0e9;
    static const char* lastWhy = nullptr;
    const auto now = juce::Time::getMillisecondCounterHiRes();
    if (why == lastWhy && now - lastMs < 10000.0)
        return;
    lastWhy = why;
    lastMs = now;
    crashguard::note (std::string ("window order (a07c8bfb guard): ") + why);
}

// Skipped while a modal component was up: matched again from the message loop once it is gone (not from inside any
// bring-to-front, so never part of the loop above; a dialog closing does not always bring the main window to the front)
void matchWindowOrderAfterModal()
{
    static bool pending = false;
    if (pending)
        return;
    pending = true;
    juce::Timer::callAfterDelay (250, [] {
        pending = false;
        if (juce::Component::getCurrentlyModalComponent() != nullptr)
            matchWindowOrderAfterModal();
        else
            matchWindowOrderToScreen();
    });
}
} // namespace

int windowOrderDepthForTest() noexcept { return windowOrderDepth(); }
int windowOrderTripsForTest() noexcept { return windowOrderTrips(); }

void matchWindowOrderToScreen()
{
    auto* owner = mainWindow().getComponent();
    if (owner == nullptr)
        return;
    // Crash a07c8bfb (0.1.34 Linux, opening a .lynx; round 190wq's UI monkey hit it within a minute under load: plain
    // clicks, Esc, a drag): with a modal component up this was endless. Raising a window above the main window brings
    // JUCE's modal components to the front (Component::internalBroughtToFront -> ModalComponentManager::
    // bringModalComponentsToFront), which brings the main window (or another window) to the front again, whose
    // brought-to-front listener (OrderKeeper) called this again, until the stack overflowed. Structurally:
    // - never re-entered: a call made while one runs is that one's own echo;
    // - no toFront at all while any modal component is up: JUCE keeps the modal one in front and would undo the order
    //   at once anyway. The order is matched again at the next bring-to-front after the modal one is gone (the main
    //   window coming back to the front when the dialog closes).
    if (windowOrderDepth() > 0)
    {
        noteWindowOrderRefused ("re-entry refused");
        return;
    }
    if (juce::Component::getCurrentlyModalComponent() != nullptr)
    {
        noteWindowOrderRefused ("skipped, a modal component is up");
        matchWindowOrderAfterModal();
        return;
    }
    struct Depth
    {
        Depth() noexcept { ++windowOrderDepth(); }
        ~Depth() { --windowOrderDepth(); }
    } const reentry;

    // the windows above the main window, from the lowest up (raising them in that order keeps their order). Issue #188
    // (round 190ir): a minimised window is not on the screen, so it is not put back above the main window in JUCE's list
    // (isShowing: visible and not minimised). Up there it counted as covering the main window where it had been: on
    // X11 JUCE asks the windows above in its list, and those clicks were lost (cmake/LynxPatchJuce.cmake, fix 38).
    std::vector<juce::Component*> above;
    auto& desktop = juce::Desktop::getInstance();
    for (int i = 0; i < desktop.getNumComponents(); ++i)
        if (auto* c = desktop.getComponent (i); c != owner && c->isShowing() && ! c->isAlwaysOnTop() && ! nativechild::isAttached (*c)
                                                 && isAboveMainWindow (*c))
            above.push_back (c);

   #if JUCE_WINDOWS
    std::map<HWND, int> depth; // 0 = the topmost window on the screen
    int d = 0;
    for (auto h = GetTopWindow (nullptr); h != nullptr; h = GetWindow (h, GW_HWNDNEXT))
        depth[h] = d++;
    const auto depthOf = [&depth] (juce::Component* c) {
        const auto it = depth.find ((HWND) c->getWindowHandle());
        return it == depth.end() ? std::numeric_limits<int>::max() : it->second;
    };
    std::stable_sort (above.begin(), above.end(), [&] (juce::Component* a, juce::Component* b) { return depthOf (a) > depthOf (b); });
   #endif

    // issue #116: the main window's native child windows (panels, docked plugin windows) first, in their stacking order,
    // so a drop lands on the one in front (JUCE looks for the target through its list of desktop windows, from the end)
    {
        auto children = nativechild::attachedChildren (owner->getWindowHandle());
        children.erase (std::remove_if (children.begin(), children.end(), [] (juce::Component* c) { return ! c->isVisible(); }), children.end());
        above.insert (above.begin(), children.begin(), children.end());
    }

    // JUCE's list already in that order after the main window: nothing to do (no window is touched)
    const auto indexOf = [&desktop] (juce::Component* c) {
        for (int i = 0; i < desktop.getNumComponents(); ++i)
            if (desktop.getComponent (i) == c)
                return i;
        return -1;
    };
    if (dockstack::listMatches<juce::Component*> (owner, above, indexOf))
        return;

   #if JUCE_WINDOWS
    // Round 190ev (issue #152, "flickering windows"): only JUCE's list changes. The screen already has this order (the
    // children were read from the system, the owned windows are always above their owner), and raising every one of
    // them with SetWindowPos each time the main window was activated made each child window jump to the top for a
    // moment and be drawn again: every panel and docked window flickered on a focus change.
    for (auto* c : above)
        if (auto* peer = c->getPeer())
            peer->handleBroughtToFront();
   #else
    for (auto* c : above)
        c->toFront (false);
   #endif
}


// --- round 190ev: LYNX's own editor windows docked like FL's plugin windows -------------------------------------

namespace
{
Workspace* editorDock = nullptr;
bool editorsDetached = false;

// Round 190jy: Settings › General › "Draw docked LYNX editors in the main window" (off by default); the environment's
// LYNX_EDITORS_IN_MAIN=1 / 0 wins (measurements, tests)
bool& editorsInMainSetting()
{
    static bool on = false;
    return on;
}

bool editorsInMainNow()
{
   #if JUCE_WINDOWS
    static const auto forced = juce::SystemStats::getEnvironmentVariable ("LYNX_EDITORS_IN_MAIN", {}).trim();
    return forced == "1" || (forced != "0" && editorsInMainSetting());
   #else
    return false; // (no holes elsewhere: the docked editors stay native child windows there)
   #endif
}

// The docked LYNX editor windows (native children or drawn by the main window), oldest first
std::vector<juce::Component::SafePointer<juce::DocumentWindow>>& dockedEditors()
{
    static std::vector<juce::Component::SafePointer<juce::DocumentWindow>> list;
    std::erase_if (list, [] (const auto& w) { return w == nullptr; });
    return list;
}

// A window the main window can draw: none of a hosted plugin's editors, no native view of its own inside (a hosted
// plugin's view, an OpenGL preview: they would be windows of the main window drawn over everything)
bool mainWindowCanDraw (juce::DocumentWindow& window)
{
    if ((bool) window.getProperties().getWithDefault ("lynxKeepOwnWindow", false) || window.isAlwaysOnTop())
        return false;
    std::function<bool (juce::Component&)> plain = [&plain] (juce::Component& c) {
        if (dynamic_cast<juce::AudioProcessorEditor*> (&c) != nullptr)
            return false;
       #if JUCE_WINDOWS
        if (dynamic_cast<juce::HWNDComponent*> (&c) != nullptr)
            return false;
       #endif
        for (auto* child : c.getChildren())
            if (! plain (*child))
                return false;
        return true;
    };
    return plain (window);
}

// A click anywhere in a docked editor window brings it in front of the panels and docked windows (JUCE's own
// "brought to front on click" asks the system to activate a child window, which is not the same thing).
struct DockClickRaise final : juce::MouseListener
{
    void mouseDown (const juce::MouseEvent& e) override
    {
        auto* top = editorWindowOf (e.eventComponent);
        if (top == nullptr)
            return;
        if (editorDock != nullptr && editorDock->hasEditorWindow (*top)) // (round 190jy: drawn by the main window)
        {
            editorDock->raiseEditorWindow (*top);
            return;
        }
        if (! nativechild::isAttached (*top))
            return;
        top->toFront (false);
        nativechild::raiseOverlays();
    }
};

DockClickRaise& dockClickRaise()
{
    static DockClickRaise raiser;
    return raiser;
}

// A docked window moved or resized by its title bar or border (JUCE's dragger): its title bar stays inside the
// workspace, and its native window goes exactly where JUCE meant it (in the parent's own scale, ui/NativeChild.h).
// Round 190jy: an editor drawn by the main window is kept inside the workspace the same way.
struct DockPlaceKeeper final : juce::ComponentListener
{
    bool busy = false;
    void componentMovedOrResized (juce::Component& c, bool, bool) override
    {
        if (busy || editorDock == nullptr)
            return;
        const auto inMain = editorDock->hasEditorWindow (c);
        if (! inMain && ! nativechild::isAttached (c))
            return;
        const juce::ScopedValueSetter<bool> guard (busy, true);
        auto r = nativechild::boundsIn (c, *editorDock);
        const auto area = editorDock->getLocalBounds();
        // round 191t: a docked LYNX editor that grew past the workspace (its Scaling menu, its content) shrinks to it again
        // when it can be resized (its corner stays reachable); its place keeps the dragger's looser rule below
        if (r.getWidth() > area.getWidth() || r.getHeight() > area.getHeight())
        {
            const auto fitted = dockedFit (c, r, area);
            r.setSize (fitted.getWidth(), fitted.getHeight());
        }
        r.setX (juce::jlimit (-r.getWidth() + 80, juce::jmax (0, area.getWidth() - 80), r.getX()));
        r.setY (juce::jlimit (0, juce::jmax (0, area.getHeight() - 24), r.getY()));
        if (inMain)
        {
            if (r != c.getBounds())
                c.setBounds (r);
            return;
        }
        if (r != nativechild::boundsIn (c, *editorDock) || ! nativechild::isPlacedAt (c, *editorDock, r))
            nativechild::place (c, *editorDock, r);
    }
};

DockPlaceKeeper& dockPlaceKeeper()
{
    static DockPlaceKeeper keeper;
    return keeper;
}

// Round 190jy: keys nothing in an editor drawn by the main window used go to the main window's shortcuts as from any
// docked editor (runSecondaryWindowKey), and stop there: they don't go on up to the main window's own keyPressed (the
// typing piano, the panels' keys), exactly as when the editor was a window of its own. Tab still moves the focus.
struct EditorKeys final : juce::KeyListener
{
    bool keyPressed (const juce::KeyPress& key, juce::Component*) override
    {
        if (key.isKeyCode (juce::KeyPress::tabKey))
            return false;
        runSecondaryWindowKey (key);
        return true;
    }
};

EditorKeys& editorKeys()
{
    static EditorKeys keys;
    return keys;
}

// LYNX's title bar for a docked window (a child window has no native one): the close button alone, no shadow
void useDockedLook (juce::DocumentWindow& window)
{
    auto* content = window.getContentComponent();
    const auto contentW = content != nullptr ? content->getWidth() : window.getWidth();
    const auto contentH = content != nullptr ? content->getHeight() : window.getHeight();
    window.setDropShadowEnabled (false);
    window.setUsingNativeTitleBar (false);
    window.setTitleBarButtonsRequired (juce::DocumentWindow::closeButton, false);
    window.setTitleBarHeight (26);
    if (content != nullptr)
        window.setContentComponentSize (contentW, contentH);
}

// Docks the window (off the desktop, no parent) as a native child window of the main window at `r` (the workspace's
// coordinates). False: no native window to dock in (left as it was).
bool dockAsChildWindow (juce::DocumentWindow& window, Workspace& area, juce::Rectangle<int> r, bool visible, bool raise = true)
{
    // a TopLevelWindow keeps its own style flags (JUCE makes it a top-level window again when it sees others)
    if (! nativechild::attach (window, area, window.getDesktopWindowStyleFlags()))
        return false;
    nativechild::place (window, area, r);
    area.addDockedFrame (window); // (placed again with the panels when the main window's native window is made again)
    nativechild::forwardUnusedKeys (window);
    nativechild::raiseOnAnyClick (window);
    window.setVisible (visible);
    if (visible && raise)
    {
        window.toFront (false);
        noteEditorRaised (window); // (issue #191: opened by a press in a panel, it stays in front of that panel)
    }
    nativechild::raiseOverlays();
    return true;
}

// Round 190jy: the window drawn by the main window at `r` (the workspace's coordinates). False: it can't be (left as it was).
bool dockInMainWindow (juce::DocumentWindow& window, Workspace& area, juce::Rectangle<int> r, bool visible, bool raise = true)
{
    if (! mainWindowCanDraw (window) || ! area.addEditorWindow (window, r))
        return false;
    window.addKeyListener (&editorKeys());
    window.setVisible (visible);
    if (raise)
    {
        area.raiseEditorWindow (window);
        noteEditorRaised (window); // (issue #191)
    }
    else
        area.updateEditorHoles();
    return true;
}

void listenAsDocked (juce::DocumentWindow& window)
{
    window.getProperties().set ("lynxDockedWindow", true);
    window.addMouseListener (&dockClickRaise(), true);
    window.addComponentListener (&dockPlaceKeeper());
    auto& list = dockedEditors();
    if (std::none_of (list.begin(), list.end(), [&window] (const auto& w) { return w.getComponent() == &window; }))
        list.emplace_back (&window);
}
} // namespace

void setEditorDock (Workspace* workspace)
{
    editorDock = workspace;
}

juce::Component* editorDockArea()
{
    return editorDock;
}

void setEditorsDetached (bool detached)
{
    editorsDetached = detached;
}

bool editorsInMainWindow()
{
    return editorsInMainNow();
}

bool editorsInMainWindowSetting()
{
    return editorsInMainSetting();
}

void setEditorsInMainWindow (bool on)
{
    if (editorsInMainSetting() == on)
        return;
    editorsInMainSetting() = on;
    moveDockedEditors (editorsInMainNow());
}

bool isEditorInMainWindow (const juce::Component& window)
{
    return editorDock != nullptr && editorDock->hasEditorWindow (window);
}

std::vector<juce::DocumentWindow*> dockedEditorWindows()
{
    std::vector<juce::DocumentWindow*> out;
    for (const auto& w : dockedEditors())
        out.push_back (w.getComponent());
    return out;
}

juce::Component* editorWindowOf (juce::Component* c)
{
    for (auto* p = c; p != nullptr; p = p->getParentComponent())
        if ((bool) p->getProperties().getWithDefault ("lynxEditorInMainWindow", false))
            return p;
    return c != nullptr ? c->getTopLevelComponent() : nullptr;
}

int moveDockedEditors (bool intoMainWindow)
{
    auto* area = editorDock;
    if (area == nullptr || area->getWindowHandle() == nullptr)
        return 0;
    // each one keeps its place in the stacking order of the main window's native children: the moved window (or its
    // anchor) goes right above the sibling that was right below it
    int moved = 0;
    for (auto* w : dockedEditorWindows())
    {
        const auto inMain = area->hasEditorWindow (*w);
        if (inMain == intoMainWindow || (intoMainWindow && ! mainWindowCanDraw (*w)))
            continue;
        auto* stand = inMain ? area->editorAnchorForTest (*w) : static_cast<juce::Component*> (w); // (its native place now)
        if (stand == nullptr)
            continue;
        const auto siblings = nativechild::attachedChildren (area->getWindowHandle()); // (bottom up)
        juce::Component* below = nullptr;
        for (std::size_t i = 0; i < siblings.size(); ++i)
            if (siblings[i] == stand)
                below = i > 0 ? siblings[i - 1] : nullptr;
        const auto visible = w->isVisible();
        const auto r = nativechild::boundsIn (*w, *area);
        w->setVisible (false);
        if (intoMainWindow)
        {
            area->removeDockedFrame (*w);
            nativechild::stopForwardingUnusedKeys (*w);
            nativechild::stopRaiseOnAnyClick (*w);
            nativechild::detach (*w);
            if (! dockInMainWindow (*w, *area, r, visible, false))
            {
                dockAsChildWindow (*w, *area, r, visible, false); // (back as it was)
                nativechild::placeJustAbove (*w, below);
                continue;
            }
            if (auto* anchor = area->editorAnchorForTest (*w))
                nativechild::placeJustAbove (*anchor, below);
        }
        else
        {
            w->removeKeyListener (&editorKeys());
            area->removeEditorWindow (*w);
            if (! dockAsChildWindow (*w, *area, r, visible, false))
                continue;
            nativechild::placeJustAbove (*w, below);
        }
        ++moved;
    }
    nativechild::raiseOverlays(); // (the holes follow)
    area->updateEditorHoles();
    return moved;
}

bool dockOrKeepAbove (juce::DocumentWindow& window, bool showWhenDone)
{
    if (nativechild::isAttached (window) || isEditorInMainWindow (window))
        return true;
    auto* area = editorDock;
    // issue #191: opened from a floating panel window in the Clip-launch or Simple layout, it would dock behind that
    // window: it opens as a window of its own (above the main window, as the panel) instead
    const auto fromFloating = layoutstyle::current() != layoutstyle::Style::pattern && openedFromFloatingPanel();
    // round 190wv (W4 item 1, Windows): a window made off the desktop (DocumentWindow's addToDesktop false) docks without a
    // top-level window made first (three native windows per editor before: made, made again for the native title bar,
    // then a child window), and goes on the desktop only when it does not dock
    const auto madeOff = ! window.isOnDesktop() && window.getParentComponent() == nullptr;
    const auto toDesktop = [&window, madeOff] {
        if (! madeOff)
            return;
        window.addToDesktop (window.getDesktopWindowStyleFlags()); // (shown as its visible flag says)
    };
    if (area == nullptr || editorsDetached || fromFloating || ! nativechild::dockingEnabled() || ! area->isShowing() || ! (window.isOnDesktop() || madeOff))
    {
        toDesktop();
        if (showWhenDone) // PR #509 (FKHR26): it was kept hidden until now; can't dock: shown as its own window, as before
        {
            window.setVisible (true);
            keepAboveMainWindow (window);
            window.toFront (true);
            return false;
        }
        keepAboveMainWindow (window);
        return false;
    }

    // where its code put it (centred, aligned, remembered) and the size of what it shows
    const auto screen = window.isOnDesktop() ? window.getScreenBounds() : window.getBounds();
    const auto visible = window.isVisible() || showWhenDone;

    // off the desktop first, so no top-level window is made again on the way: LYNX's title bar (a child window has no
    // native one) with the close button alone (no minimise / maximise of the system's kind for a child window), and no
    // drop shadow (JUCE's shadow is a set of top-level windows)
    window.setVisible (false);
    window.removeFromDesktop();
    useDockedLook (window);

    // round 191t: inside the workspace, a resizable window shrunk to it (191q: LYNX Tune's bottom was out of reach on a
    // 1080p notebook at 125-150 %), the title bar and the close button reachable
    const auto r = dockedFit (window, area->getLocalArea (nullptr, screen).withSize (window.getWidth(), window.getHeight()), area->getLocalBounds());

    // round 190jy: drawn by the main window when the setting is on (and it can be), else a native child window
    const auto docked = (editorsInMainNow() && dockInMainWindow (window, *area, r, visible)) || dockAsChildWindow (window, *area, r, visible);
    if (! docked)
    {
        window.setUsingNativeTitleBar (true);
        window.addToDesktop (window.getDesktopWindowStyleFlags());
        window.setVisible (visible);
        keepAboveMainWindow (window);
        return false;
    }
    listenAsDocked (window);
    return true;
}

namespace
{
bool dockFitOn = true;
}

void setDockFitForTest (bool on)
{
    dockFitOn = on;
}

bool editorsDetachedNow()
{
    return editorsDetached;
}

juce::Rectangle<int> dockedFit (juce::Component& window, juce::Rectangle<int> r, juce::Rectangle<int> area)
{
    if (area.getWidth() <= 0 || area.getHeight() <= 0 || r.isEmpty())
        return r;
    if (! dockFitOn) // (RC-3: the place clamped into the workspace, the size kept)
    {
        r.setX (juce::jlimit (area.getX(), juce::jmax (area.getX(), area.getRight() - r.getWidth()), r.getX()));
        r.setY (juce::jlimit (area.getY(), juce::jmax (area.getY(), area.getBottom() - r.getHeight()), r.getY()));
        return r;
    }
    // how it may be sized: a ResizableWindow by its own switch and constrainer, a docked plugin frame by DockedSizing
    juce::ComponentBoundsConstrainer* limits = nullptr;
    bool resizable = false;
    if (auto* rw = dynamic_cast<juce::ResizableWindow*> (&window))
    {
        resizable = rw->isResizable() && ! rw->isFullScreen() && ! rw->isMinimised();
        limits = rw->getConstrainer();
    }
    else if (auto* sizing = dynamic_cast<DockedSizing*> (&window))
    {
        limits = sizing->dockedLimits();
        resizable = limits != nullptr;
    }
    const auto fits = [&area] (juce::Rectangle<int> b) { return b.getWidth() <= area.getWidth() && b.getHeight() <= area.getHeight(); };
    if (resizable && ! fits (r))
    {
        juce::ComponentBoundsConstrainer none;
        auto* c = limits != nullptr ? limits : &none;
        const auto old = r;
        // the constrainer's own answer for the workspace's size, as a drag of the bottom-right corner (both sides), the
        // bottom edge (an aspect ratio then follows the height) or the right edge (it follows the width)
        const auto shrunk = [&] (bool bottom, bool right) {
            auto b = r.withSize (juce::jmin (r.getWidth(), area.getWidth()), juce::jmin (r.getHeight(), area.getHeight()));
            // (limits far out: a window's "keep on screen" amounts must not act here, an empty limit would squash it)
            c->checkBounds (b, old, { -(1 << 20), -(1 << 20), 1 << 21, 1 << 21 }, false, false, bottom, right);
            return b.withPosition (old.getPosition()); // (the corner's drag keeps the top-left)
        };
        // first both sides by one factor (an editor scales its body with the smaller side: shrinking one side alone left
        // the rest of the window empty canvas), then the constrainer's own answers
        const auto factor = juce::jmin ((double) area.getWidth() / (double) r.getWidth(), (double) area.getHeight() / (double) r.getHeight());
        auto best = r.withSize ((int) std::floor (r.getWidth() * factor), (int) std::floor (r.getHeight() * factor));
        c->checkBounds (best, old, { -(1 << 20), -(1 << 20), 1 << 21, 1 << 21 }, false, false, true, true);
        best.setPosition (old.getPosition());
        if (keepsProportionNow() && dynamic_cast<KeepsProportion*> (&window) != nullptr) // (round 192c: the page's own proportion)
        {
            const auto size = sizeWithin (window, { old.getWidth(), old.getHeight() }, { area.getWidth(), area.getHeight() });
            best = old.withSize (juce::jmax (size.x, c->getMinimumWidth()), juce::jmax (size.y, c->getMinimumHeight()));
        }
        if (! fits (best) || best.isEmpty())
            best = shrunk (true, true);
        for (const auto [bottom, right] : { std::pair { true, false }, std::pair { false, true } })
        {
            if (fits (best))
                break;
            if (const auto b = shrunk (bottom, right); fits (b) || (b.getWidth() <= best.getWidth() && b.getHeight() <= best.getHeight()))
                best = b;
        }
        // never larger than it was, never empty
        if (best.getWidth() <= old.getWidth() && best.getHeight() <= old.getHeight() && ! best.isEmpty())
            r = best;
    }
    // moved as little as possible: its title bar never above the workspace, its right end (the close button) inside when it is
    // wider than the workspace (core/WindowFit.h, as a window of its own on its screen)
    const auto placed = windowfit::place ({ r.getX(), r.getY(), r.getWidth(), r.getHeight() }, { area.getX(), area.getY(), area.getWidth(), area.getHeight() });
    return { placed.x, placed.y, placed.w, placed.h };
}

bool fitDockedWindow (juce::Component& window)
{
    auto* area = editorDock;
    if (area == nullptr || area->getWidth() <= 0 || area->getHeight() <= 0)
        return false;
    const auto inMain = area->hasEditorWindow (window);
    const auto native = ! inMain && nativechild::isAttached (window);
    if (! inMain && ! native && window.getParentComponent() != area)
        return false;
    const auto now = nativechild::boundsIn (window, *area);
    const auto r = dockedFit (window, now, area->getLocalBounds());
    if (r == now)
        return false;
    if (native)
        nativechild::place (window, *area, r);
    else
        window.setBounds (r);
    return true;
}

// --- issue #191 (round 190mx): editors opened by a press in a panel stay in front of it ------------------------

namespace
{
bool fix191On()
{
    static const bool on = ! juce::lynxSwitchedOff ("LYNX_FIX191");
    return on;
}

struct PressRaised
{
    juce::Component::SafePointer<juce::Component> window;
    juce::Time press; // the mouse-down time of the press that raised it
};

std::vector<PressRaised>& pressRaised()
{
    static std::vector<PressRaised> list;
    return list;
}

// The mouse-down time of the press going on now (a button is held), if any
std::optional<juce::Time> pressNow()
{
    for (const auto& source : juce::Desktop::getInstance().getMouseSources())
        if (source.isDragging()) // (a button is down: JUCE sets its state before it sends the press)
            return source.getLastMouseDownTime();
    return std::nullopt;
}

bool isFloatingPanelWindow (const juce::Component* c)
{
    const auto* top = c != nullptr ? c->getTopLevelComponent() : nullptr;
    return top != nullptr && top != mainWindow().getComponent() && (bool) top->getProperties().getWithDefault ("lynxPanel", false);
}
} // namespace

void noteEditorRaised (juce::Component& window)
{
    if (! fix191On())
        return;
    const auto press = pressNow();
    if (! press)
        return;
    auto& list = pressRaised();
    // (only the current press matters: what an older press raised is forgotten)
    std::erase_if (list, [&] (const PressRaised& r) { return r.window == nullptr || r.press != *press || r.window.getComponent() == &window; });
    list.push_back ({ &window, *press });
}

void keepPressRaisedEditorsInFront (const juce::MouseEvent& press)
{
    auto& list = pressRaised();
    if (list.empty())
        return;
    const auto raised = std::exchange (list, {});
    auto any = false;
    for (const auto& r : raised)
    {
        auto* w = r.window.getComponent();
        if (w == nullptr || r.press != press.mouseDownTime || ! w->isVisible())
            continue;
        if (editorDock != nullptr && editorDock->hasEditorWindow (*w)) // (round 190jy: drawn by the main window)
            editorDock->raiseEditorWindow (*w);
        else if (nativechild::isAttached (*w))
            w->toFront (false);
        else
            continue; // (a window of its own is above the panels anyway)
        any = true;
    }
    if (any)
        nativechild::raiseOverlays();
}

bool openedFromFloatingPanel()
{
    if (! fix191On())
        return false;
    const auto mouse = juce::Desktop::getInstance().getMainMouseSource();
    const auto recentPress = mouse.isDragging() || juce::Time::getCurrentTime() - mouse.getLastMouseDownTime() < juce::RelativeTime::seconds (1.0);
    if (recentPress)
        return isFloatingPanelWindow (mouse.getComponentUnderMouse());
    return isFloatingPanelWindow (juce::Component::getCurrentlyFocusedComponent());
}

void setWindowScreenPosition (juce::Component& window, juce::Point<int> screenTopLeft)
{
    if (editorDock != nullptr && nativechild::isAttached (window))
    {
        const auto r = nativechild::boundsIn (window, *editorDock);
        nativechild::place (window, *editorDock, r.withPosition (editorDock->getLocalPoint (nullptr, screenTopLeft)));
        return;
    }
    if (editorDock != nullptr && editorDock->hasEditorWindow (window)) // (round 190jy: a child component of the desktop)
    {
        window.setTopLeftPosition (editorDock->getLocalPoint (nullptr, screenTopLeft));
        return;
    }
    window.setTopLeftPosition (screenTopLeft);
}

// issue #541 (round 191ab)
bool appInFront()
{
    if (juce::lynxMenuForegroundOverride >= 0) // (the self-test's simulated state)
        return juce::lynxMenuForegroundOverride != 0;
    return juce::Process::isForegroundProcess();
}

bool appLeftFront()
{
    static const bool off = juce::lynxSwitchedOff ("LYNX_FIX610");
    struct State
    {
        bool seenInFront = false;
        juce::uint32 outSince = 0;
    };
    // (the self-test's simulated state has its own: the real one goes on after the check as if it had not run)
    static State real, simulated;
    auto& state = juce::lynxMenuForegroundOverride >= 0 ? simulated : real;
    if (off)
        return false;
    if (appInFront())
    {
        state.seenInFront = true;
        state.outSince = 0;
        return false;
    }
    if (! state.seenInFront)
        return false;
    const auto now = juce::Time::getMillisecondCounter();
    if (state.outSince == 0)
        state.outSince = juce::jmax ((juce::uint32) 1, now);
#if JUCE_LINUX || JUCE_BSD
    return now - state.outSince >= 250;
#else
    return true;
#endif
}

// round 192b
namespace
{
juce::FileChooserDialogBox* openBuiltInDialog()
{
    auto* modal = juce::ModalComponentManager::getInstanceWithoutCreating();
    return modal != nullptr ? dynamic_cast<juce::FileChooserDialogBox*> (modal->getModalComponent (0)) : nullptr;
}

// Escape cancels the built-in dialog while its name field has the keyboard too: the field used the key up, and the Cancel
// button's shortcut never saw it.
void escapeCancels (juce::Component& part, juce::FileChooserDialogBox& box)
{
    for (auto* child : part.getChildren())
        if (auto* field = dynamic_cast<juce::TextEditor*> (child))
            field->onEscapeKey = [safe = juce::Component::SafePointer<juce::FileChooserDialogBox> (&box)] {
                if (safe != nullptr)
                    safe->setVisible (false); // (what its Cancel button does)
            };
        else
            escapeCancels (*child, box);
}

#if JUCE_LINUX || JUCE_BSD
// The window a dialog opened now belongs to: the dialog that blocks the others, else the one with the keyboard focus, the
// active one, the main window (no menus, tooltips or minimised windows; a docked window's is the main window). May be null.
juce::Component* fileDialogOwner()
{
    const auto windowOf = [] (juce::Component* c) -> juce::Component* {
        auto* top = c != nullptr ? c->getTopLevelComponent() : nullptr;
        if (top != nullptr && nativechild::isAttached (*top))
            top = mainWindow().getComponent();
        auto* peer = top != nullptr ? top->getPeer() : nullptr;
        if (peer == nullptr || ! top->isShowing() || top->getBounds().isEmpty() || peer->isMinimised()
            || (peer->getStyleFlags() & juce::ComponentPeer::windowIsTemporary) != 0)
            return nullptr;
        return top;
    };
    if (auto* modal = juce::ModalComponentManager::getInstanceWithoutCreating())
        for (int i = 0; i < modal->getNumModalComponents(); ++i)
            if (auto* window = windowOf (modal->getModalComponent (i)))
                return window;
    if (auto* window = windowOf (juce::Component::getCurrentlyFocusedComponent()))
        return window;
    if (auto* window = windowOf (juce::TopLevelWindow::getActiveTopLevelWindow()))
        return window;
    return windowOf (mainWindow().getComponent());
}

// An open file dialog and the window it belongs to. A window that closes while its dialog is open hands it to the main window.
class FileDialogTie final : public juce::ComponentListener
{
public:
    explicit FileDialogTie (juce::Component* w) : before (windowhints::childProcesses()) { follow (w); }
    ~FileDialogTie() override { follow (nullptr); }

    // the dialog has been launched
    void launched()
    {
        if (owner == nullptr)
            return;
        box = openBuiltInDialog();
        if (box == nullptr)
            for (const auto id : windowhints::childProcesses())
                if (std::find (before.begin(), before.end(), id) == before.end())
                    program.ids.push_back (id);
        tie();
    }

private:
    void componentBeingDeleted (juce::Component&) override { handOver(); }
    void componentVisibilityChanged (juce::Component& c) override
    {
        if (! c.isVisible())
            handOver();
    }

    void follow (juce::Component* w)
    {
        if (owner != nullptr)
            owner->removeComponentListener (this);
        owner = w;
        if (owner != nullptr)
            owner->addComponentListener (this);
    }

    void handOver()
    {
        auto* main = mainWindow().getComponent();
        follow (main != owner && main != nullptr && main->isShowing() ? main : nullptr);
        tie();
    }

    // LYNX's own dialog, or the dialog program's window, to the owner
    void tie()
    {
        if (owner == nullptr)
            return;
        if (box != nullptr)
            windowhints::setDialogOwner (*box, *owner);
        else if (! program.ids.empty())
        {
            search = std::make_shared<const windowhints::DialogProcesses> (program); // (ends the search for an earlier owner)
            windowhints::followDialogProgram (*owner, search);
        }
    }

    juce::Component* owner = nullptr;
    juce::Component::SafePointer<juce::FileChooserDialogBox> box;
    std::vector<unsigned long> before;    // LYNX's child processes just before the launch
    windowhints::DialogProcesses program; // zenity / kdialog, started by this launch
    std::shared_ptr<const windowhints::DialogProcesses> search; // the search for its window: over with the dialog
};
#endif
} // namespace

bool fileDialogOwnerOff()
{
    const auto is = [] (const char* name, const char* value) { return juce::SystemStats::getEnvironmentVariable (name, {}) == value; };
    return is ("LYNX_DIALOG_OWNER", "0") && is ("LYNX_TEST_MODE", "1");
}

void launchFileDialog (juce::FileChooser& chooser, int flags, std::function<void (const juce::FileChooser&)> callback)
{
   #if JUCE_LINUX || JUCE_BSD
    if (auto* owner = fileDialogOwnerOff() ? nullptr : fileDialogOwner())
    {
        auto tie = std::make_shared<FileDialogTie> (owner); // (lives as long as the chooser keeps the callback)
        chooser.launchAsync (flags, [tie, callback = std::move (callback)] (const juce::FileChooser& done) mutable {
            tie.reset();
            if (callback)
                callback (done);
        });
        tie->launched();
    }
    else
   #endif
        chooser.launchAsync (flags, std::move (callback));
    if (auto* box = openBuiltInDialog())
        escapeCancels (*box, *box);
}

} // namespace lynx
