#pragma once

// A JSFX script's own display (@gfx; issue #568, round 193a, docs/design/JSFX.md stage 3).
//
// - The script draws on a thread of this component into a picture; the message thread only copies the finished picture to
//   the window, and only the rows that changed. While the display is not on the screen the thread sleeps.
// - Input goes to that thread in order: a click shorter than a frame still reaches the script (one frame down, one up).
// - A menu (gfx_showmenu) blocks the script, as in REAPER, and nothing else.
// - A script that loops for more than two seconds in @gfx is stopped (ysfx_lynx_stop_gfx); the sound goes on, and the
//   display says so with a "Try again" button. Closing the window in the middle of a frame stops the frame too.
// - A script that waits for ever (a file on a network drive that is gone) cannot be stopped: closing the window leaves its
//   thread behind with the script it needs. It ends when the wait does; the window, the plugin and LYNX close without it.
// - Sizes: gfx_w x gfx_h is the component's size, or that times the display's scale for a script that sets gfx_ext_retina.

#include <atomic>
#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx
{
namespace jsfx { class Instance; }

class JsfxDisplay : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    struct Closer { void operator() (JsfxDisplay* display) const; };
    using Ptr = std::unique_ptr<JsfxDisplay, Closer>;
    static Ptr make (jsfx::Instance& instance);
    static int leftBehind(); // threads still in a frame (a file that does not come, pictures being loaded) though their display closed
    static void pumpLeftBehindForTest(); // (what the message loop does for them)

    struct Status
    {
        bool running = false; // on the screen and drawing
        bool stopped = false; // it took too long; "Try again" starts it again
        int frames = 0;       // pictures the script made
        int published = 0;    // of these, the ones that differed from the one before
        double lastFrameMs = 0;
    };
    virtual Status status() const = 0;
    virtual juce::Image picture() const = 0; // the last finished one (tests, pictures)
    // tests and pictures: draws as if on the screen, at this scale
    virtual void setShownForTest (bool shown, float scale = 1.0f) = 0;
    virtual void restart() = 0; // "Try again"
    // after how long a frame is stopped (tests); for the first frame too
    virtual void setTimeLimit (int milliseconds) = 0;
    // what the message loop would do now (tests that have none running)
    virtual void pumpForTest() = 0;
    // the end of it (Closer): false when its thread is stuck, then this object must stay
    virtual bool close() = 0;
    // a menu the script opened, answered without showing it (tests)
    std::function<int (const juce::String& spec)> menuForTest;
};
#if LYNX_JSFX_TEST_HOOKS // (never in a release: CMakeLists.txt)
// message thread: called when the watch-dog has found a frame too long and before it stops it
std::function<void()>& jsfxStopDecidedHook();
#endif
} // namespace lynx
