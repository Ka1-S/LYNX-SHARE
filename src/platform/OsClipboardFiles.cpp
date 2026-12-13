// Issue #366 (round 190tp): the files on the system clipboard (platform/OsClipboardFiles.h). A file of its own: X11's
// headers define Status, None, Bool... as macros, which clash with LYNX's own names.
#include "platform/OsClipboardFiles.h"
#include "engine/SafeText.h"

#include "core/OsPaste.h"
#include "platform/Paths.h"

#define JUCE_GUI_BASICS_INCLUDE_XHEADERS 1
#include <juce_gui_basics/juce_gui_basics.h>

#include <atomic>
#include <chrono>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
 #include <shlobj.h> // DROPFILES
#endif

#if JUCE_LINUX || JUCE_BSD
namespace juce
{
extern ::Window juce_messageWindowHandle; // (JUCE's own clipboard requests use this window too)
}
#endif

namespace lynx::osclip
{
#if JUCE_MAC
// platform/OsClipboardFilesMac.mm
juce::StringArray macPasteboardFiles();
juce::String macPasteboardChangeCount();
#endif

namespace
{
struct State
{
    bool allowInTestRun = false;
    std::function<juce::StringArray()> provider;
    std::function<juce::String()> token;
    juce::String tokenAtOwnCopy;
    bool ownCopyNoted = false;
};

State& state()
{
    static State s;
    return s;
}

bool mayRead()
{
    static const bool envAllows = juce::SystemStats::getEnvironmentVariable ("LYNX_SYSTEM_CLIPBOARD", {}) == "1";
    return ! platform::testMode() || envAllows || state().allowInTestRun;
}

juce::StringArray existingOnly (const juce::StringArray& in)
{
    juce::StringArray out;
    for (const auto& p : in)
        if (p.isNotEmpty() && juce::File::isAbsolutePath (p) && juce::File (p).exists() && ! out.contains (p))
            out.add (p);
    return out;
}

#if JUCE_LINUX || JUCE_BSD
// One X11 selection request (as JUCE's ClipboardHelpers::requestSelectionContent, for targets JUCE does not ask for):
// the owner writes the CLIPBOARD in `target` form into a property of JUCE's message window; up to ~250 ms.
juce::String requestTarget (::Display* display, Atom selection, const char* targetName)
{
    auto* x = juce::X11Symbols::getInstance();
    const auto target = x->xInternAtom (display, targetName, False);
    const auto property = x->xInternAtom (display, "LYNX_FILES_SEL", False);
    x->xConvertSelection (display, selection, target, property, juce::juce_messageWindowHandle, CurrentTime);
    x->xFlush (display);
    for (int tries = 0; tries < 62; ++tries)
    {
        XEvent event;
        if (x->xCheckTypedWindowEvent (display, juce::juce_messageWindowHandle, SelectionNotify, &event))
        {
            if (event.xselection.property != property)
                return {}; // the owner does not offer that form
            juce::XWindowSystemUtilities::GetXProperty prop (display, juce::juce_messageWindowHandle, property, 0L, 1L << 20, true, AnyPropertyType);
            if (prop.success && prop.actualFormat == 8 && prop.data != nullptr)
                return juce::String::fromUTF8 ((const char*) prop.data, (int) prop.numItems);
            return {};
        }
        juce::Thread::sleep (4);
    }
    return {};
}

struct X11Read
{
    juce::StringArray files;
    juce::String token;
};

X11Read readX11 (bool wantFiles)
{
    X11Read out;
    auto* system = juce::XWindowSystem::getInstanceWithoutCreating();
    auto* display = system != nullptr ? system->getDisplay() : nullptr;
    if (display == nullptr || juce::juce_messageWindowHandle == 0)
        return out;
    auto* x = juce::X11Symbols::getInstance();
    juce::XWindowSystemUtilities::ScopedXLock lock;
    const auto clipboard = x->xInternAtom (display, "CLIPBOARD", False);
    const auto owner = x->xGetSelectionOwner (display, clipboard);
    out.token = juce::String::toHexString ((juce::int64) owner);
    if (owner == None || owner == juce::juce_messageWindowHandle || ! wantFiles)
        return out; // (nothing, or LYNX's own copy: its text is LYNX's)
    for (const auto* target : { "text/uri-list", "x-special/gnome-copied-files" })
    {
        const auto text = requestTarget (display, clipboard, target);
        const auto paths = ospaste::pathsOfText (text.toStdString());
        for (const auto& p : paths)
            out.files.add (lynx::utf8text::toJuce (p));
        if (! out.files.isEmpty())
            break;
    }
    out.token << "|" << out.files.joinIntoString ("\n");
    return out;
}
#endif
} // namespace

#if JUCE_WINDOWS
juce::StringArray filesOfHdrop (void* hdrop)
{
    juce::StringArray out;
    if (hdrop == nullptr)
        return out;
    const auto size = GlobalSize ((HGLOBAL) hdrop);
    const auto* base = static_cast<const char*> (GlobalLock ((HGLOBAL) hdrop));
    if (base == nullptr)
        return out;
    // DROPFILES: pFiles = the offset of the list; fWide = UTF-16 names; the list ends with an empty name
    if (size >= sizeof (DROPFILES))
    {
        const auto* df = reinterpret_cast<const DROPFILES*> (base);
        if (df->pFiles >= sizeof (DROPFILES) && df->pFiles < size)
        {
            if (df->fWide)
            {
                const auto* p = reinterpret_cast<const wchar_t*> (base + df->pFiles);
                const auto* end = reinterpret_cast<const wchar_t*> (base + size);
                while (p < end && *p != 0)
                {
                    const auto* q = p;
                    while (q < end && *q != 0)
                        ++q;
                    out.add (juce::String (p, (size_t) (q - p)));
                    p = q + 1;
                }
            }
            else
            {
                const auto* p = base + df->pFiles;
                const auto* end = base + size;
                while (p < end && *p != 0)
                {
                    const auto* q = p;
                    while (q < end && *q != 0)
                        ++q;
                    out.add (juce::String (juce::CharPointer_UTF8 (p), juce::CharPointer_UTF8 (q))); // (ANSI names: ASCII kept)
                    p = q + 1;
                }
            }
        }
    }
    GlobalUnlock ((HGLOBAL) hdrop);
    return out;
}
#endif

juce::StringArray readSystemFiles()
{
#if JUCE_WINDOWS
    juce::StringArray out;
    if (! IsClipboardFormatAvailable (CF_HDROP))
        return out;
    for (int attempt = 0; attempt < 5; ++attempt) // (another program may hold the clipboard for a moment)
    {
        if (OpenClipboard (nullptr))
        {
            if (auto handle = GetClipboardData (CF_HDROP))
                out = filesOfHdrop (handle);
            CloseClipboard();
            break;
        }
        juce::Thread::sleep (10);
    }
    return out;
#elif JUCE_MAC
    return macPasteboardFiles();
#elif JUCE_LINUX || JUCE_BSD
    return readX11 (true).files;
#else
    return {};
#endif
}

juce::StringArray filesOfText (const juce::String& text)
{
    juce::StringArray out;
    if (text.length() > 1 << 20)
        return out;
    for (const auto& p : ospaste::pathsOfText (text.toStdString()))
        out.add (lynx::utf8text::toJuce (p));
    return existingOnly (out).size() == out.size() ? out : juce::StringArray(); // (all of them files, or it is text)
}

juce::StringArray files()
{
    auto& s = state();
    if (s.provider)
        return existingOnly (s.provider());
    if (! mayRead())
        return {};
    auto found = existingOnly (readSystemFiles());
    if (found.isEmpty())
        found = existingOnly (filesOfText (juce::SystemClipboard::getTextFromClipboard()));
    return found;
}

juce::String changeToken()
{
    auto& s = state();
    if (s.token)
        return s.token();
    if (s.provider)
        return s.provider().joinIntoString ("\n");
    if (! mayRead())
        return {};
#if JUCE_WINDOWS
    return juce::String ((juce::int64) GetClipboardSequenceNumber());
#elif JUCE_MAC
    return macPasteboardChangeCount();
#elif JUCE_LINUX || JUCE_BSD
    // (the owner and its file list: a file manager that keeps the selection across copies is told apart by the list;
    // with no list, the text decides)
    auto read = readX11 (true);
    if (read.files.isEmpty())
        read.token << "|" << juce::String::toHexString (juce::SystemClipboard::getTextFromClipboard().hashCode64());
    return read.token;
#else
    return {};
#endif
}

void noteOwnCopy()
{
    auto& s = state();
    s.tokenAtOwnCopy = changeToken();
    s.ownCopyNoted = true;
}

juce::StringArray filesToPaste (bool lynxHasContent, const std::function<bool (const juce::String&)>& accepts)
{
    if (! ospaste::enabled)
        return {};
    auto found = files();
    if (accepts)
    {
        juce::StringArray usable;
        for (const auto& f : found)
            if (accepts (f))
                usable.add (f);
        found = usable;
    }
    const auto& s = state();
    const auto changed = ! s.ownCopyNoted || changeToken() != s.tokenAtOwnCopy;
    return ospaste::choose (true, ! found.isEmpty(), lynxHasContent, changed) == ospaste::Source::systemFiles ? found : juce::StringArray();
}

void allowInTestRun (bool allow)
{
    state().allowInTestRun = allow;
}

juce::String hdropSelfTestForChecks()
{
#if JUCE_WINDOWS
    const auto build = [] (bool wide, const std::vector<std::wstring>& names) {
        std::vector<char> bytes (sizeof (DROPFILES));
        for (const auto& n : names)
        {
            if (wide)
            {
                const auto* p = reinterpret_cast<const char*> (n.c_str());
                bytes.insert (bytes.end(), p, p + (n.size() + 1) * sizeof (wchar_t));
            }
            else
            {
                for (const auto c : n)
                    bytes.push_back ((char) c);
                bytes.push_back (0);
            }
        }
        for (std::size_t i = 0; i < (wide ? sizeof (wchar_t) : 1); ++i)
            bytes.push_back (0);
        auto memory = GlobalAlloc (GMEM_MOVEABLE, bytes.size());
        if (auto* p = static_cast<char*> (GlobalLock (memory)))
        {
            std::memcpy (p, bytes.data(), bytes.size());
            auto* df = reinterpret_cast<DROPFILES*> (p);
            *df = {};
            df->pFiles = sizeof (DROPFILES);
            df->fWide = wide ? TRUE : FALSE;
            GlobalUnlock (memory);
        }
        return memory;
    };
    const std::vector<std::wstring> names { L"C:\\Samples\\Loop A.wav", L"D:\\x\\Hit B c.wav" };
    auto wide = build (true, names);
    auto narrow = build (false, names);
    const auto w = filesOfHdrop (wide), n = filesOfHdrop (narrow);
    GlobalFree (wide);
    GlobalFree (narrow);
    const juce::StringArray want { "C:\\Samples\\Loop A.wav", "D:\\x\\Hit B c.wav" };
    if (w != want)
        return "wide: " + w.joinIntoString (" | ");
    if (n != want)
        return "ANSI: " + n.joinIntoString (" | ");
    return {};
#else
    return {};
#endif
}

void setProviderForChecks (std::function<juce::StringArray()> provider, std::function<juce::String()> token)
{
    auto& s = state();
    s.provider = std::move (provider);
    s.token = std::move (token);
    s.tokenAtOwnCopy = {};
    s.ownCopyNoted = false;
}

// ---- the checks' stand-in for a file manager (X11): another connection owns CLIPBOARD and answers in one form ----------
#if JUCE_LINUX || JUCE_BSD
namespace
{
struct FakeOwner
{
    ::Display* display = nullptr;
    ::Window window = 0;
    Atom clipboard = 0, targets = 0, offered = 0;
    std::string data;
    std::atomic<bool> stop { false };
    std::atomic<int> answered { 0 };
    std::thread thread;

    void run()
    {
        auto* x = juce::X11Symbols::getInstance();
        while (! stop.load())
        {
            while (x->xPending (display) > 0)
            {
                XEvent event;
                x->xNextEvent (display, &event);
                if (event.type == SelectionClear)
                    return;
                if (event.type != SelectionRequest)
                    continue;
                const auto& r = event.xselectionrequest;
                XEvent reply {};
                reply.xselection.type = SelectionNotify;
                reply.xselection.display = r.display;
                reply.xselection.requestor = r.requestor;
                reply.xselection.selection = r.selection;
                reply.xselection.target = r.target;
                reply.xselection.time = r.time;
                reply.xselection.property = None;
                const auto property = r.property != None ? r.property : r.target;
                if (r.target == targets)
                {
                    Atom list[] = { targets, offered };
                    x->xChangeProperty (display, r.requestor, property, XA_ATOM, 32, PropModeReplace, (const unsigned char*) list, 2);
                    reply.xselection.property = property;
                }
                else if (r.target == offered)
                {
                    x->xChangeProperty (display, r.requestor, property, offered, 8, PropModeReplace, (const unsigned char*) data.data(), (int) data.size());
                    reply.xselection.property = property;
                    ++answered;
                }
                x->xSendEvent (display, r.requestor, False, 0, &reply);
                x->xFlush (display);
            }
            std::this_thread::sleep_for (std::chrono::milliseconds (2));
        }
    }
};

std::unique_ptr<FakeOwner>& fakeOwner()
{
    static std::unique_ptr<FakeOwner> owner;
    return owner;
}
} // namespace

juce::String startFakeOwnerForChecks (const juce::String& target, const juce::String& content)
{
    stopFakeOwnerForChecks();
    // never on a desktop's clipboard: WSLg's :0 hands CLIPBOARD to Windows, and an owner already there is somebody's copy
    const auto displayName = juce::SystemStats::getEnvironmentVariable ("DISPLAY", {});
    if (displayName.isEmpty() || (displayName == ":0" && juce::File ("/mnt/wslg").isDirectory()))
        return "skipped: the display is a desktop's (" + displayName + ")";
    auto* x = juce::X11Symbols::getInstance();
    auto owner = std::make_unique<FakeOwner>();
    owner->display = x->xOpenDisplay (nullptr);
    if (owner->display == nullptr)
        return "skipped: no X display";
    owner->clipboard = x->xInternAtom (owner->display, "CLIPBOARD", False);
    if (x->xGetSelectionOwner (owner->display, owner->clipboard) != None)
    {
        x->xCloseDisplay (owner->display);
        return "skipped: the clipboard already has an owner";
    }
    owner->targets = x->xInternAtom (owner->display, "TARGETS", False);
    owner->offered = x->xInternAtom (owner->display, target.toRawUTF8(), False);
    owner->data = content.toStdString();
    const auto root = x->xDefaultRootWindow (owner->display);
    XSetWindowAttributes attributes {};
    owner->window = x->xCreateWindow (owner->display, root, 0, 0, 1, 1, 0, CopyFromParent, InputOnly, nullptr, 0, &attributes);
    x->xSetSelectionOwner (owner->display, owner->clipboard, owner->window, CurrentTime);
    x->xFlush (owner->display);
    if (x->xGetSelectionOwner (owner->display, owner->clipboard) != owner->window)
    {
        x->xDestroyWindow (owner->display, owner->window);
        x->xCloseDisplay (owner->display);
        return "skipped: could not own the clipboard";
    }
    auto* raw = owner.get();
    owner->thread = std::thread ([raw] { raw->run(); });
    fakeOwner() = std::move (owner);
    return {};
}

int fakeOwnerAnswersForChecks()
{
    return fakeOwner() != nullptr ? fakeOwner()->answered.load() : 0;
}

void stopFakeOwnerForChecks()
{
    auto& owner = fakeOwner();
    if (owner == nullptr)
        return;
    owner->stop = true;
    if (owner->thread.joinable())
        owner->thread.join();
    auto* x = juce::X11Symbols::getInstance();
    x->xDestroyWindow (owner->display, owner->window); // (CLIPBOARD has no owner again)
    x->xCloseDisplay (owner->display);
    owner.reset();
}
#else
juce::String startFakeOwnerForChecks (const juce::String&, const juce::String&) { return "skipped: not X11"; }
int fakeOwnerAnswersForChecks() { return 0; }
void stopFakeOwnerForChecks() {}
#endif
} // namespace lynx::osclip
