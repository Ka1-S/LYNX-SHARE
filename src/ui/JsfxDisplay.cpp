#include "ui/JsfxDisplay.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include <ysfx.h>

#if JUCE_MAC
 #include <mach/mach.h>
 #include <pthread.h>
#elif JUCE_LINUX
 #include <sys/resource.h>
 #include <sys/syscall.h>
 #include <unistd.h>
#endif

#include "engine/JsfxFormat.h"
#include "engine/OwnActivity.h"
#include "engine/SafeText.h"
#include "ui/I18n.h"
#if JUCE_MAC
 #include "ui/MotionOverlayMac.h"
#endif
#include "ui/NativeChild.h"
#include "ui/Theme.h"

namespace lynx
{
namespace
{
constexpr int firstFrameLimit = 20000; // ms: the first frame loads the script's pictures

// The processor time of the thread that made it, read from another one
struct ThreadTime
{
   #if JUCE_MAC
    const mach_port_t thread = pthread_mach_thread_np (pthread_self());
    long long ms() const
    {
        thread_basic_info_data_t info;
        mach_msg_type_number_t count = THREAD_BASIC_INFO_COUNT;
        if (thread_info (thread, THREAD_BASIC_INFO, (thread_info_t) &info, &count) != KERN_SUCCESS)
            return 0;
        return (long long) (info.user_time.seconds + info.system_time.seconds) * 1000 + (info.user_time.microseconds + info.system_time.microseconds) / 1000;
    }
   #else
    const ThreadCpuClock clock;
    long long ms() const { return clock.ms(); }
   #endif
};
constexpr int maxPixels = 8192;        // a side of the picture

std::uint32_t modsOf (juce::ModifierKeys m)
{
    std::uint32_t out = 0;
    if (m.isShiftDown()) out |= ysfx_mod_shift;
    if (m.isCtrlDown()) out |= ysfx_mod_ctrl;
    if (m.isAltDown()) out |= ysfx_mod_alt;
   #if JUCE_MAC
    if (m.isCommandDown()) out |= ysfx_mod_super; // (elsewhere JUCE's command key is Ctrl)
   #endif
    return out;
}

std::uint32_t buttonsOf (juce::ModifierKeys m)
{
    std::uint32_t out = 0;
    if (m.isLeftButtonDown()) out |= ysfx_button_left;
    if (m.isMiddleButtonDown()) out |= ysfx_button_middle;
    if (m.isRightButtonDown()) out |= ysfx_button_right;
    return out;
}

std::uint32_t keyOf (const juce::KeyPress& key)
{
    const auto code = key.getKeyCode();
    struct Entry { int juceKey; std::uint32_t ysfxKey; };
    const Entry table[] = {
        { juce::KeyPress::leftKey, ysfx_key_left }, { juce::KeyPress::rightKey, ysfx_key_right },
        { juce::KeyPress::upKey, ysfx_key_up }, { juce::KeyPress::downKey, ysfx_key_down },
        { juce::KeyPress::pageUpKey, ysfx_key_page_up }, { juce::KeyPress::pageDownKey, ysfx_key_page_down },
        { juce::KeyPress::homeKey, ysfx_key_home }, { juce::KeyPress::endKey, ysfx_key_end },
        { juce::KeyPress::insertKey, ysfx_key_insert }, { juce::KeyPress::deleteKey, ysfx_key_delete },
        { juce::KeyPress::backspaceKey, ysfx_key_backspace }, { juce::KeyPress::escapeKey, ysfx_key_escape },
        { juce::KeyPress::returnKey, 13 }, { juce::KeyPress::tabKey, 9 },
        { juce::KeyPress::F1Key, ysfx_key_f1 }, { juce::KeyPress::F2Key, ysfx_key_f2 }, { juce::KeyPress::F3Key, ysfx_key_f3 },
        { juce::KeyPress::F4Key, ysfx_key_f4 }, { juce::KeyPress::F5Key, ysfx_key_f5 }, { juce::KeyPress::F6Key, ysfx_key_f6 },
        { juce::KeyPress::F7Key, ysfx_key_f7 }, { juce::KeyPress::F8Key, ysfx_key_f8 }, { juce::KeyPress::F9Key, ysfx_key_f9 },
        { juce::KeyPress::F10Key, ysfx_key_f10 }, { juce::KeyPress::F11Key, ysfx_key_f11 }, { juce::KeyPress::F12Key, ysfx_key_f12 },
    };
    for (const auto& e : table)
        if (e.juceKey == code)
            return e.ysfxKey;
    auto character = (std::uint32_t) key.getTextCharacter();
    if (key.getModifiers().isCtrlDown() && character >= 1 && character <= 26)
        character += 'a' - 1;
    if (character == 0 && code > 0 && code < 256)
        character = (std::uint32_t) juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) code);
    return character;
}

juce::MouseCursor cursorOf (int id) // the numbers of Windows' system cursors, as REAPER takes them
{
    switch (id)
    {
        case 32513: return juce::MouseCursor::IBeamCursor;
        case 32514: case 32650: return juce::MouseCursor::WaitCursor;
        case 32515: return juce::MouseCursor::CrosshairCursor;
        case 32640: case 32646: return juce::MouseCursor::UpDownLeftRightResizeCursor;
        case 32642: return juce::MouseCursor::TopLeftCornerResizeCursor;
        case 32643: return juce::MouseCursor::TopRightCornerResizeCursor;
        case 32644: return juce::MouseCursor::LeftRightResizeCursor;
        case 32645: return juce::MouseCursor::UpDownResizeCursor;
        case 32649: return juce::MouseCursor::PointingHandCursor;
        default: return juce::MouseCursor::NormalCursor;
    }
}

struct MenuDeleter { void operator() (ysfx_menu_t* m) const noexcept { ysfx_menu_free (m); } };

juce::PopupMenu menuOf (const juce::String& spec)
{
    std::vector<std::pair<juce::PopupMenu, juce::String>> open (1); // (the innermost submenu last)
    std::vector<bool> enabled { true }, ticked { false };
    const std::unique_ptr<ysfx_menu_t, MenuDeleter> parsed (ysfx_parse_menu (spec.toRawUTF8()));
    const auto close = [&] {
        auto done = std::move (open.back());
        const bool on = enabled.back(), tick = ticked.back();
        open.pop_back(), enabled.pop_back(), ticked.pop_back();
        open.back().first.addSubMenu (done.second, std::move (done.first), on, nullptr, tick);
    };
    if (parsed != nullptr)
        for (std::uint32_t i = 0; i < parsed->insn_count; ++i)
        {
            const auto& in = parsed->insns[i];
            const auto name = in.name != nullptr ? lynx::utf8text::toJuce (in.name) : juce::String();
            const auto on = (in.item_flags & ysfx_menu_item_disabled) == 0, tick = (in.item_flags & ysfx_menu_item_checked) != 0;
            switch (in.opcode)
            {
                case ysfx_menu_item: open.back().first.addItem ((int) in.id, name.isNotEmpty() ? name : juce::String (" "), on, tick); break;
                case ysfx_menu_separator: open.back().first.addSeparator(); break;
                case ysfx_menu_sub:
                    open.emplace_back (juce::PopupMenu(), name);
                    enabled.push_back (on), ticked.push_back (tick);
                    break;
                case ysfx_menu_endsub:
                    if (open.size() > 1)
                        close();
                    break;
            }
        }
    while (open.size() > 1)
        close();
    return std::move (open.front().first);
}

// The displays compute their frames in turns, a few at once: however many windows are open, most of the processor stays with
// the sound. Whoever waits longest is next; a frame that is still at it after half a second (it waits for a file, a menu is
// open, a loop does not end) no longer counts
class Turns
{
public:
    // false: `leave` came first
    bool take (const void* who, const std::function<bool()>& leave)
    {
        std::unique_lock lock (mutex);
        queue.push_back (who);
        while (! leave())
        {
            const auto now = juce::Time::getMillisecondCounterHiRes();
            const auto busy = std::count_if (drawing.begin(), drawing.end(), [now] (const auto& d) { return now - d.second < overtakenAfter; });
            if (queue.front() == who && busy < atOnce)
            {
                queue.pop_front();
                drawing.emplace_back (who, now);
                changed.notify_all(); // (the next in the queue may find another place)
                return true;
            }
            changed.wait_for (lock, std::chrono::milliseconds (50));
        }
        queue.erase (std::find (queue.begin(), queue.end(), who));
        changed.notify_all();
        return false;
    }
    void give (const void* who)
    {
        {
            const std::scoped_lock lock (mutex);
            drawing.erase (std::find_if (drawing.begin(), drawing.end(), [who] (const auto& d) { return d.first == who; }));
        }
        changed.notify_all();
    }
    void wakeAll() { changed.notify_all(); }
    static Turns& get()
    {
        static Turns turns;
        return turns;
    }
    const int atOnce = juce::jlimit (1, 3, juce::SystemStats::getNumPhysicalCpus() / 3);

private:
    static constexpr double overtakenAfter = 500.0; // ms
    std::mutex mutex;
    std::condition_variable changed;
    std::deque<const void*> queue;
    std::vector<std::pair<const void*, double>> drawing;
};

class Display final : public JsfxDisplay, private juce::Thread, private juce::AsyncUpdater, private juce::Timer
{
public:
    explicit Display (jsfx::Instance& i) : Thread ("JSFX display"), instance (i), fx (jsfx::effect (i))
    {
        setOpaque (true);
        setWantsKeyboardFocus (true);
        tryAgain.setButtonText (tr ("Try again"));
        tryAgain.onClick = [this] { restart(); };
        addChildComponent (tryAgain);
        startThread (juce::Thread::Priority::low);
    }

    bool close() override
    {
        closed = true;
        signalThreadShouldExit();
        notify();
        menuDone.signal();
        wake.signal();
        Turns::get().wakeAll();
        // a frame in progress normally ends at once; one that loads its pictures, or waits, ends without this component: the
        // window does not wait for it, and it is not cut short (a script that set up half of its things would keep it so)
        auto ended = waitForThreadToExit (250);
        jsfx::displayClosed (instance);
        if (! ended)
        {
            const std::scoped_lock lock (orphanLock);
            ended = finished;
            orphan = ! finished;
            if (orphan)
            {
                const std::scoped_lock all (leftLock);
                left.push_back (this);
            }
        }
        if (ended)
        {
            stopTimer(); // (else it goes on as the watch-dog)
            waitForThreadToExit (-1); // (its last lines)
            ysfx_lynx_stop_gfx (fx, false);
        }
        cancelPendingUpdate();
        return ended;
    }

    // the displays left behind: `left` while their thread is at it, `endedOnes` until the message thread deletes them
    static inline std::mutex leftLock;
    static inline std::vector<Display*> left, endedOnes;
    static void deleteEnded()
    {
        std::vector<Display*> done;
        {
            const std::scoped_lock lock (leftLock);
            done.swap (endedOnes);
        }
        for (auto* d : done)
        {
            d->waitForThreadToExit (-1); // (its last lines)
            delete d;
        }
    }
    static int leftNow()
    {
        const std::scoped_lock lock (leftLock);
        return (int) left.size();
    }
    static void pumpLeft()
    {
        {
            const std::scoped_lock lock (leftLock);
            for (auto* d : left)
                d->watch();
        }
        deleteEnded();
    }

    Status status() const override
    {
        Status s;
        s.running = active.load();
        s.stopped = stopped.load();
        s.frames = frames.load();
        s.published = published.load();
        s.lastFrameMs = lastFrameMs.load();
        return s;
    }
    juce::Image picture() const override
    {
        const std::scoped_lock lock (pictureLock);
        return front.createCopy();
    }
    void setShownForTest (bool on, float s) override
    {
        forced = on;
        setScale (s);
        updateActive();
    }
    void setTimeLimit (int milliseconds) override { timeLimit = milliseconds; }
    void pumpForTest() override
    {
        handleUpdateNowIfNeeded();
        timerCallback();
    }

    void restart() override
    {
        if (! stopped.load())
            return;
        stopped.store (false);
        cutShort.store (false);
        tryAgain.setVisible (false);
        repaint();
        wake.signal();
    }

    // --- painting (message thread) -----------------------------------------------------------------------------------
    void paint (juce::Graphics& g) override
    {
        if (! forced)
            setScale (g.getInternalContext().getPhysicalPixelScaleFactor());
        juce::Image image;
        {
            const std::scoped_lock lock (pictureLock);
            image = front;
        }
        if (image.isValid())
        {
            const auto same = image.getWidth() == getWidth() && image.getHeight() == getHeight();
            if (same)
                g.drawImageAt (image, 0, 0);
            else
            {
                g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
                g.drawImage (image, getLocalBounds().toFloat());
            }
        }
        else
            g.fillAll (theme::colour::bg0);
        if (stopped.load() || cutShort.load())
        {
            g.fillAll (theme::colour::bg0.withAlpha (0.86f));
            g.setColour (theme::colour::textPrimary);
            g.setFont (theme::font (theme::type::body));
            g.drawFittedText (tr ("This display took too long and was stopped. The sound goes on."), messageArea(), juce::Justification::centredBottom, 3, 1.0f);
        }
    }

    void resized() override
    {
        auto below = getLocalBounds().withTrimmedTop (messageArea().getBottom() + 10);
        tryAgain.setBounds (below.removeFromTop (26).withSizeKeepingCentre (120, 26));
        const std::scoped_lock lock (inputLock);
        width = getWidth();
        height = getHeight();
        wake.signal();
    }

    // --- input (message thread) --------------------------------------------------------------------------------------
    void mouseMove (const juce::MouseEvent& e) override { mouse (e, buttonsOf (e.mods)); }
    void mouseDrag (const juce::MouseEvent& e) override { mouse (e, buttonsOf (e.mods)); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        grabKeyboardFocus();
        mouse (e, buttonsOf (e.mods));
    }
    void mouseUp (const juce::MouseEvent& e) override { mouse (e, buttonsOf (juce::ModifierKeys::getCurrentModifiers()) & ~buttonsOf (e.mods)); }
    void mouseEnter (const juce::MouseEvent& e) override { over = true, mouse (e, buttonsOf (e.mods)); }
    void mouseExit (const juce::MouseEvent& e) override { over = false, mouse (e, buttonsOf (e.mods)); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        {
            const std::scoped_lock lock (inputLock);
            wheelY += w.deltaY * (w.isReversed ? -1.0 : 1.0);
            wheelX += w.deltaX;
        }
        mouse (e, buttonsOf (e.mods));
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        const auto code = keyOf (key);
        if (code == 0 || stopped.load())
            return false;
        {
            const std::scoped_lock lock (inputLock);
            keys.push_back ({ code, modsOf (key.getModifiers()), true });
            if (std::none_of (held.begin(), held.end(), [&] (const auto& h) { return h.first == key.getKeyCode(); }))
                held.emplace_back (key.getKeyCode(), code);
        }
        wake.signal();
        // Only a script that reads keys keeps them; Esc, Space and the Ctrl / Cmd combinations stay LYNX's (and the
        // script's too), so playback and the shortcuts work while its window is in front
        const auto mods = key.getModifiers();
        return ysfx_lynx_gfx_reads_keys (fx) && ! mods.isCtrlDown() && ! mods.isCommandDown() && ! key.isKeyCode (juce::KeyPress::escapeKey)
               && ! key.isKeyCode (juce::KeyPress::spaceKey);
    }
    bool keyStateChanged (bool) override
    {
        const std::scoped_lock lock (inputLock);
        for (auto it = held.begin(); it != held.end();)
            if (! juce::KeyPress::isKeyCurrentlyDown (it->first))
            {
                keys.push_back ({ it->second, modsOf (juce::ModifierKeys::getCurrentModifiers()), false });
                it = held.erase (it);
            }
            else
                ++it;
        return false;
    }
    void focusGained (FocusChangeType) override { focused = true; }
    void focusLost (FocusChangeType) override
    {
        focused = false;
        const std::scoped_lock lock (inputLock); // (keys let go in another window are never reported here)
        for (const auto& h : held)
            keys.push_back ({ h.second, 0, false });
        held.clear();
    }

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int x, int y) override
    {
        std::vector<std::string> names;
        for (const auto& f : files)
            if (names.size() < 64 && juce::File::isAbsolutePath (f) && juce::File (f).existsAsFile())
            {
                jsfx::allowDroppedFile (instance, juce::File (f)); // this one file, to read, until the plugin closes
                names.push_back (f.toStdString());
            }
        if (names.empty())
            return;
        const std::scoped_lock lock (inputLock);
        droppedNow = std::move (names);
        dropWaiting = true;
        const auto s = pixelScale.load();
        lastMouse.x = juce::roundToInt ((float) x * s), lastMouse.y = juce::roundToInt ((float) y * s);
        mice.push_back (lastMouse);
        wake.signal();
    }

    void visibilityChanged() override { updateActive(); }
    void parentHierarchyChanged() override { updateActive(); }

private:
    struct Key { std::uint32_t code, mods; bool press; };
    struct Mouse { int x = 0, y = 0; std::uint32_t buttons = 0, mods = 0; };

    jsfx::Instance& instance;
    ysfx_t* const fx;
    const std::shared_ptr<void> kept = jsfx::keepAlive (instance);
    bool closed = false; // (message thread)
    std::mutex orphanLock; // the two below; the worker holds it while it uses `instance`
    bool orphan = false, finished = false;
    juce::TextButton tryAgain;

    std::mutex inputLock; // the fields below, up to the next blank line
    int width = 0, height = 0;
    std::vector<Key> keys;
    std::vector<std::pair<int, std::uint32_t>> held; // JUCE's key code, the script's
    std::deque<Mouse> mice;
    Mouse lastMouse, sent; // the newest one, the one the script has
    double wheelX = 0, wheelY = 0;
    std::vector<std::string> droppedNow;
    bool dropWaiting = false;

    std::atomic<bool> active { false }, stopped { false }, cutShort { false }, over { false }, focused { false };
    std::atomic<float> scale { 1.0f };      // of the display the window is on
    std::atomic<float> pixelScale { 1.0f }; // the script's pixels per point of the component
    std::unique_ptr<ThreadTime> workerTime; // made by the worker, read by the message thread while `drawing`
    std::atomic<bool> drawing { false };
    std::mutex stopLock; // `drawing`, `cutShort` and the script's stop switch change together: no frame is stopped after its end
    std::atomic<long long> drawingSince { 0 }; // the worker's processor time when the frame began
    std::atomic<int> frames { 0 }, published { 0 }, timeLimit { 2000 }, cursor { 32512 };
    std::atomic<double> lastFrameMs { 0 }, screenRate { 60.0 };
    juce::WaitableEvent wake, menuDone;
    bool forced = false;

    mutable std::mutex pictureLock; // front, dirtyTop, dirtyBottom
    juce::Image front;
    int dirtyTop = 0, dirtyBottom = 0;

    std::mutex menuLock; // the menu fields
    juce::String menuSpec;
    juce::Point<int> menuAt;
    int menuId = 0, menuResult = 0;
    bool menuWanted = false;

    // the worker's own
    std::vector<std::uint32_t> canvas, shown;
    int canvasW = 0, canvasH = 0;
    juce::Image back;
    std::vector<std::string> dropped;
    bool drewOnce = false;

    juce::Rectangle<int> messageArea() const { return getLocalBounds().reduced (16, 8).withBottom (juce::jmax (30, getHeight() / 2)); }

    void setScale (float s)
    {
        s = juce::jlimit (1.0f, 4.0f, s);
        if (std::abs (scale.exchange (s) - s) > 0.001f)
            wake.signal();
    }

    void mouse (const juce::MouseEvent& e, std::uint32_t buttons)
    {
        {
            const auto s = pixelScale.load();
            const std::scoped_lock lock (inputLock);
            Mouse m { juce::roundToInt (e.position.x * s), juce::roundToInt (e.position.y * s), buttons, modsOf (e.mods) };
            // moves with the same buttons replace each other; where a button went down or up is a step of its own
            const auto before = mice.size() > 1 ? mice[mice.size() - 2].buttons : sent.buttons;
            if (! mice.empty() && mice.back().buttons == m.buttons && before == m.buttons)
                mice.back() = m;
            else
                mice.push_back (m);
            lastMouse = m;
            if (mice.size() > 256)
                mice.pop_front();
        }
        wake.signal();
    }

    bool onScreen() const
    {
        if (forced)
            return true;
        if (! isShowing())
            return false;
        const auto* peer = getPeer();
        if (peer == nullptr || peer->isMinimised())
            return false;
       #if JUCE_MAC
        return ! ui::maclayer::windowCovered (peer->getNativeHandle());
       #else
        return ! nativechild::coveredBySiblingWindows (*this); // (Windows; elsewhere nothing tells)
       #endif
    }
    void updateActive()
    {
        if (closed)
            return;
        const auto now = onScreen();
        if (now && ! forced)
            if (const auto* screen = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()))
                if (const auto hz = screen->verticalFrequencyHz.value_or (0.0); hz >= 20.0)
                    screenRate.store (hz);
        // as long as it is in a window at all: nobody tells it when a minimised, covered or hidden window comes back
        // (isShowing() is false for a minimised one, too)
        const auto inWindow = forced || getPeer() != nullptr;
        if (inWindow && ! isTimerRunning())
            startTimerHz (5);
        else if (! inWindow)
            stopTimer();
        if (active.exchange (now) != now && now)
            wake.signal();
    }
    void timerCallback() override
    {
        if (! closed)
            updateActive(); // (a minimised or covered window tells nobody)
        watch();
    }
    void watch()
    {
        if (! drawing.load() || cutShort.load())
            return;
        const auto limit = drewFirst.load() ? timeLimit.load() : juce::jmax (timeLimit.load(), forced ? 0 : firstFrameLimit);
        // (its processor time: a frame that waits, for a slow disk or for the user in a menu, is no endless one)
        if (workerTime->ms() - drawingSince.load() <= limit)
            return;
       #if LYNX_JSFX_TEST_HOOKS
        if (const auto& hook = jsfxStopDecidedHook())
            hook();
       #endif
        { // (again: the frame may just have ended by itself)
            const std::scoped_lock lock (stopLock);
            if (! drawing.load() || cutShort.load() || workerTime->ms() - drawingSince.load() <= limit)
                return;
            cutShort.store (true);
            ysfx_lynx_stop_gfx (fx, true);
        }
        if (! closed)
            repaint();
    }
    std::atomic<bool> drewFirst { false };

    // the worker asks for this: a new picture, a cursor, a menu, the end of a stopped frame
    void handleAsyncUpdate() override
    {
        int top = 0, bottom = 0, pictureHeight = 0;
        {
            const std::scoped_lock lock (pictureLock);
            top = std::exchange (dirtyTop, 0), bottom = std::exchange (dirtyBottom, 0);
            pictureHeight = front.getHeight();
        }
        if (bottom > top && pictureHeight > 0)
        {
            const auto k = (float) getHeight() / (float) pictureHeight;
            repaint (juce::Rectangle<float> (0.0f, (float) top * k, (float) getWidth(), (float) (bottom - top) * k).getSmallestIntegerContainer().expanded (0, k == 1.0f ? 0 : 1));
        }
        if (const auto c = cursor.load(); c != cursorShown)
        {
            cursorShown = c;
            setMouseCursor (cursorOf (c));
        }
        if (stopped.load() != tryAgain.isVisible())
        {
            tryAgain.setVisible (stopped.load());
            repaint();
        }
        showMenuIfWanted();
    }
    int cursorShown = 32512;

    void showMenuIfWanted()
    {
        juce::String spec;
        juce::Point<int> at;
        int id = 0;
        {
            const std::scoped_lock lock (menuLock);
            if (! std::exchange (menuWanted, false))
                return;
            spec = menuSpec, at = menuAt, id = menuId;
        }
        if (menuForTest)
        {
            answerMenu (id, menuForTest (spec));
            return;
        }
        const auto s = pixelScale.load();
        const auto spot = localAreaToGlobal (juce::Rectangle<int> (juce::roundToInt ((float) at.x / s), juce::roundToInt ((float) at.y / s), 1, 1));
        menuOf (spec).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (spot).withDeletionCheck (*this),
                                     [safe = juce::Component::SafePointer<Display> (this), id] (int result) {
                                         if (safe != nullptr)
                                             safe->answerMenu (id, result);
                                     });
    }
    void answerMenu (int id, int result)
    {
        {
            // the button that opened the menu was let go inside the menu: nobody told this component
            const std::scoped_lock lock (inputLock);
            lastMouse.buttons = buttonsOf (juce::ModifierKeys::getCurrentModifiers());
            mice.clear();
            mice.push_back (lastMouse);
        }
        const std::scoped_lock lock (menuLock);
        if (id != menuId)
            return;
        menuResult = result;
        menuDone.signal();
    }

    // --- the worker ---------------------------------------------------------------------------------------------------
    void run() override
    {
        draw();
        const std::scoped_lock lock (orphanLock);
        finished = true;
        if (! orphan)
            return;
        ysfx_lynx_stop_gfx (fx, false); // (the plugin may still be there, with a new display)
        const std::scoped_lock all (leftLock);
        endedOnes.push_back (this);
        juce::MessageManager::callAsync ([] { deleteEnded(); });
        // (last: the app's end asks for `left`, and must not take the message manager away before the line above)
        left.erase (std::find (left.begin(), left.end(), this));
    }
    void draw()
    {
        const juce::ScopedNoDenormals noDenormals;
        workerTime = std::make_unique<ThreadTime>();
       #if JUCE_LINUX
        setpriority (PRIO_PROCESS, (id_t) syscall (SYS_gettid), 10); // (JUCE's low priority changes nothing here)
       #endif
        // (this plugin's last display, closed in the middle of a frame, ends it first)
        const auto waits = [this] {
            const std::scoped_lock lock (leftLock);
            return std::any_of (left.begin(), left.end(), [this] (const Display* d) { return d->fx == fx; });
        };
        while (! threadShouldExit() && waits())
            wait (10);
        auto next = juce::Time::getMillisecondCounterHiRes();
        while (! threadShouldExit())
        {
            if (! active.load() || stopped.load())
            {
                wake.wait (-1);
                next = juce::Time::getMillisecondCounterHiRes();
                continue;
            }
            if (! Turns::get().take (this, [this] { return threadShouldExit() || ! active.load(); }))
                continue;
            const auto start = juce::Time::getMillisecondCounterHiRes();
            const auto more = frame();
            Turns::get().give (this);
            const auto end = juce::Time::getMillisecondCounterHiRes();
            lastFrameMs.store (end - start);
            const auto rate = juce::jlimit (1.0, juce::jmin (60.0, screenRate.load()), (double) ysfx_get_requested_framerate (fx));
            // the next one a frame later; a display that costs more than its share leaves a third of the time free
            next = juce::jmax (next + 1000.0 / rate, end + (end - start) * 0.5);
            if (next < end)
                next = end;
            if (more) // (a button went down and up since: the up is not kept waiting)
                next = juce::jmin (next, end + 5.0);
            while (! threadShouldExit() && active.load())
            {
                const auto left = next - juce::Time::getMillisecondCounterHiRes();
                if (left < 0.5)
                    break;
                wait ((int) std::ceil (left)); // (not on `wake`: a moving mouse must not raise the frame rate)
            }
        }
    }

    static int menuCallback (void* self, const char* spec, std::int32_t x, std::int32_t y) { return static_cast<Display*> (self)->menu (spec, x, y); }
    static void cursorCallback (void* self, std::int32_t id)
    {
        auto& d = *static_cast<Display*> (self);
        if (d.cursor.exchange (id) != id)
            d.triggerAsyncUpdate();
    }
    static const char* dropCallback (void* self, std::int32_t index)
    {
        auto& d = *static_cast<Display*> (self);
        if (index < 0)
        {
            d.dropped.clear();
            return nullptr;
        }
        return (std::size_t) index < d.dropped.size() ? d.dropped[(std::size_t) index].c_str() : nullptr;
    }

    int menu (const char* spec, int x, int y)
    {
        menuDone.reset();
        {
            const std::scoped_lock lock (menuLock);
            menuSpec = lynx::utf8text::toJuce (spec);
            menuAt = { x, y };
            menuResult = 0;
            ++menuId;
            menuWanted = true;
        }
        triggerAsyncUpdate();
        while (! threadShouldExit() && ! menuDone.wait (200)) {}
        const std::scoped_lock lock (menuLock);
        ++menuId; // (an answer that comes later is nobody's)
        return menuResult;
    }

    // one @gfx; true: more input is waiting for a frame of its own
    bool frame()
    {
        std::vector<Key> newKeys;
        Mouse at;
        int w = 0, h = 0;
        double wx = 0, wy = 0;
        auto more = false;
        {
            const std::scoped_lock lock (inputLock);
            w = width, h = height;
            newKeys.swap (keys);
            at = mice.empty() ? lastMouse : mice.front();
            if (! mice.empty())
                mice.pop_front();
            sent = at;
            more = ! mice.empty();
            wx = std::exchange (wheelX, 0.0), wy = std::exchange (wheelY, 0.0);
            if (std::exchange (dropWaiting, false))
                dropped = std::move (droppedNow);
        }
        if (w <= 0 || h <= 0)
            return false;
        const auto s = ysfx_gfx_wants_retina (fx) ? scale.load() : 1.0f;
        pixelScale.store (s);
        const auto pw = juce::jlimit (1, maxPixels, juce::roundToInt ((float) w * s)), ph = juce::jlimit (1, maxPixels, juce::roundToInt ((float) h * s));
        if (pw != canvasW || ph != canvasH)
        {
            canvas.assign ((std::size_t) pw * (std::size_t) ph, 0xff000000u);
            shown.clear();
            canvasW = pw, canvasH = ph;
        }

        {
            const std::scoped_lock lock (stopLock);
            drawingSince.store (workerTime->ms());
            drawing.store (true);
        }
        ysfx_gfx_config_t config {};
        config.user_data = this;
        config.pixel_width = (std::uint32_t) pw;
        config.pixel_height = (std::uint32_t) ph;
        config.pixel_stride = (std::uint32_t) pw * 4;
        config.pixels = reinterpret_cast<std::uint8_t*> (canvas.data());
        config.scale_factor = s;
        config.show_menu = &menuCallback;
        config.set_cursor = &cursorCallback;
        config.get_drop_file = &dropCallback;
        ysfx_gfx_setup (fx, &config);
        ysfx_gfx_set_window_state (fx, focused.load(), true, over.load());
        for (const auto& k : newKeys)
            ysfx_gfx_add_key (fx, k.mods, k.code, k.press);
        ysfx_gfx_update_mouse (fx, at.mods, at.x, at.y, at.buttons, wy, wx);
        ysfx_gfx_run (fx);
        auto cut = false;
        {
            const std::scoped_lock lock (stopLock);
            drawing.store (false);
            cut = cutShort.load();
            if (cut)
                ysfx_lynx_stop_gfx (fx, false);
        }
        drewFirst.store (true);
        ++frames;
        {
            const std::scoped_lock lock (orphanLock);
            if (orphan)
                return false;
            jsfx::displayFrameDone (instance, at.buttons != 0);
        }
        if (cut && ! threadShouldExit())
        {
            stopped.store (true);
            triggerAsyncUpdate();
        }
        publish();
        return more;
    }

    // the finished picture to the message thread, when a row of it changed
    void publish()
    {
        const auto w = (std::size_t) canvasW, h = (std::size_t) canvasH;
        auto top = 0, bottom = canvasH;
        if (shown.size() == canvas.size())
        {
            const auto same = [&] (int y) { return std::memcmp (canvas.data() + (std::size_t) y * w, shown.data() + (std::size_t) y * w, w * 4) == 0; };
            while (top < bottom && same (top))
                ++top;
            while (bottom > top && same (bottom - 1))
                --bottom;
            if (top == bottom)
                return;
            std::memcpy (shown.data() + (std::size_t) top * w, canvas.data() + (std::size_t) top * w, (std::size_t) (bottom - top) * w * 4);
        }
        else
            shown = canvas;
        if (! back.isValid() || back.getWidth() != canvasW || back.getHeight() != canvasH || back.getReferenceCount() > 1)
            back = juce::Image (juce::Image::ARGB, canvasW, canvasH, false, juce::SoftwareImageType());
        {
            const juce::Image::BitmapData out (back, juce::Image::BitmapData::writeOnly);
            for (std::size_t y = 0; y < h; ++y)
            {
                const auto* from = shown.data() + y * w;
                auto* to = reinterpret_cast<std::uint32_t*> (out.getLinePointer ((int) y));
                for (std::size_t x = 0; x < w; ++x)
                    to[x] = from[x] | 0xff000000u; // (the picture is opaque; its fourth byte is the script's leftovers)
            }
        }
        {
            const std::scoped_lock lock (pictureLock);
            std::swap (front, back);
            const auto sized = back.isValid() && back.getHeight() == front.getHeight() && back.getWidth() == front.getWidth();
            if (dirtyBottom > dirtyTop && sized)
                dirtyTop = juce::jmin (dirtyTop, top), dirtyBottom = juce::jmax (dirtyBottom, bottom);
            else
                dirtyTop = sized ? top : 0, dirtyBottom = sized ? bottom : canvasH;
        }
        ++published;
        triggerAsyncUpdate();
    }
};
} // namespace

JsfxDisplay::Ptr JsfxDisplay::make (jsfx::Instance& instance) { return Ptr (new Display (instance)); }
int JsfxDisplay::leftBehind() { return Display::leftNow(); }
void JsfxDisplay::pumpLeftBehindForTest() { Display::pumpLeft(); }
#if LYNX_JSFX_TEST_HOOKS
std::function<void()>& jsfxStopDecidedHook()
{
    static std::function<void()> hook;
    return hook;
}
#endif
void JsfxDisplay::Closer::operator() (JsfxDisplay* display) const
{
    if (display->close())
        delete display;
    else if (auto* parent = display->getParentComponent())
        parent->removeChildComponent (display);
}
} // namespace lynx
