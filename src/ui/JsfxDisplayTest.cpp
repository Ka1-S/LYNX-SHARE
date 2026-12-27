#include "ui/JsfxDisplayTest.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <stdexcept>
#include <vector>
#if JUCE_LINUX
 #include <sys/resource.h>
#endif
#if defined (__GLIBC__)
 #include <malloc.h>
#endif

#include <ysfx.h>

#include "core/KnobWheel.h"
#include "engine/JsfxFormat.h"
#include "engine/PluginHost.h"
#include "engine/SafeWrite.h"
#include "ui/JsfxDisplay.h"
#include "ui/JsfxPanel.h"
#include "ui/ValueControl.h"
#include "ui/WindowOwner.h"

#if JUCE_LINUX || JUCE_WINDOWS
namespace juce::detail { bool dispatchNextMessageOnSystemQueue (bool returnIfNoPendingMessages); } // (juce_Messaging_*.cpp)
#endif

namespace lynx
{
namespace
{
struct Failed : std::runtime_error
{
    using std::runtime_error::runtime_error;
};
void require (bool ok, const juce::String& what)
{
    if (! ok)
        throw Failed (what.toStdString());
}

// A display alone: every slider hidden, a level drawn as a bar and set by a drag, text, a menu, keys, a dropped file
const char* displayScript = R"(desc:LYNX test - its own display
slider1:level=0.5<0,1,0.001>-Level
options:gfx_hz=60
in_pin:left input
in_pin:right input
out_pin:left output
out_pin:right output
@sample
spl0 *= level; spl1 *= level;
@gfx 320 200
gfx_clear = 0x402010; // blue 40, green 20, red 10
gfx_set(1, 0, 0); gfx_rect(10, 10, 50, 40);
gfx_setfont(1, "Arial", 24);
gfx_set(1, 1, 1); gfx_x = 100; gfx_y = 10; gfx_drawstr("Level");
gfx_measurestr("Level", textw, texth);
gfx_set(0, 1, 0); gfx_rect(0, gfx_h - 20, gfx_w * level, 20);
runs += 1;
(mouse_cap & 1) ? (
  !(before & 1) ? (presses += 1; pressx = mouse_x);
  mouse_y > gfx_h - 20 ? (level = mouse_x / gfx_w; slider_automate(level));
);
(mouse_cap & 2) && !(before & 2) ? (chosen = gfx_showmenu("One|!Two|>More|<Three"));
before = mouse_cap;
wheel += mouse_wheel; mouse_wheel = 0;
c = gfx_getchar(); c > 0 ? key = c;
gfx_getdropfile(0, #file) ? (
  gfx_getdropfile(-1);
  drops += 1;
  ask = 1;
);
ask ? (ask = 0; h = file_open(#file); h > 0 ? (file_var(h, got); file_close(h)) : (got = -1));
)";

// The same picture at the display's own pixels
const char* sharpScript = R"(desc:LYNX test - a sharp display
@init
gfx_ext_retina = 1;
@gfx 100 50
gfx_clear = 0;
gfx_set(1, 1, 1); gfx_rect(0, 0, gfx_w / 2, gfx_h);
seen = gfx_ext_retina;
)";

// @gfx that never ends (EEL2 ends one loop after a million turns: three inside each other are a million million million);
// the function runs in @sample too
const char* endlessScript = R"(desc:LYNX test - endless display
slider1:go=1<0,1,1>-Go
@init
function sum(n) local(s i) (s = 0; i = 0; loop(n, i += 1; s += i); while(i < 2 * n) (i += 1; s += i;); s;);
@sample
spl0 = sum(8) / 1000; spl1 = spl0;
@gfx 200 100
gfx_set(0, 0, 1); gfx_rect(0, 0, gfx_w, gfx_h);
frames += 1;
go ? (loop(1000000, loop(1000000, loop(1000000, x += 1))); sum(1000););
)";

const char* brokenScript = R"(desc:LYNX test - a display that does not compile
slider1:level=0.25<0,1,0.01>-Level
@sample
spl0 *= level; spl1 *= level;
@gfx 200 100
gfx_rect(;
)";

// Far more memory for pictures than a script gets
const char* greedyScript = R"(desc:LYNX test - pictures without end
@gfx 200 100
!done ? (
  done = 1; i = 0; ok = 0;
  loop(100, gfx_setimgdim(i, 8192, 8192) ? ok += 1; i += 1);
  i = 0; loop(100, gfx_setimgdim(i, 0, 0); i += 1);
  small = gfx_setimgdim(3, 64, 64);
  missing = gfx_loadimg(5, "no such picture.png");
  good = gfx_loadimg(8, "good.png");
  progressive = gfx_loadimg(9, "progressive.jpg");
  music = file_open("music.opus"); music > 0 ? file_close(music);
  damaged = gfx_loadimg(6, "damaged.png");
  huge = gfx_loadimg(7, "huge.png");
);
)";

// Mirrored sources that run past the picture's edges, drawn enlarged: only the picture's own rows and columns appear
const char* mirrorScript = R"(desc:LYNX test - mirrored pictures
@gfx 200 100
gfx_setimgdim(1, 16, 16);
gfx_dest = 1; gfx_set(0, 1, 0); gfx_rect(0, 0, 16, 16);
gfx_dest = -1; gfx_set(1, 0, 0); gfx_rect(0, 0, gfx_w, gfx_h);
gfx_blit(1, 1, 0, 0, 8, 16, -40, 0, 0, 32, 80);
gfx_blit(1, 1, 0, 8, 0, -40, 16, 100, 0, 80, 32);
// a picture made anew, and one of a new size: empty, not what was there
gfx_dest = 2; gfx_setimgdim(2, 64, 64); gfx_set(0, 1, 0); gfx_rect(0, 0, 64, 64);
gfx_setimgdim(2, 0, 0); gfx_setimgdim(2, 64, 64);
gfx_dest = 3; gfx_setimgdim(3, 64, 64); gfx_rect(0, 0, 64, 64); gfx_setimgdim(3, 60, 60);
gfx_dest = -1; gfx_mode = 2; // (without the pictures' alpha: an empty one would let the red through)
gfx_blit(2, 1, 0, 0, 0, 20, 20, 40, 0, 20, 20); gfx_blit(3, 1, 0, 0, 0, 20, 20, 60, 0, 20, 20);
gfx_mode = 0;
)";

// @gfx that waits for a file
const char* waitingScript = R"(desc:LYNX test - waiting display
@sample
spl0 = 0.25; spl1 = spl0;
@gfx 200 100
h = file_open("waiting.txt");
h > 0 ? file_close(h);
frames += 1;
)";

struct Script
{
    std::unique_ptr<juce::AudioPluginInstance> plugin;
    std::unique_ptr<juce::AudioProcessorEditor> panel; // (deleted first)
    JsfxDisplay* display = nullptr;

    jsfx::Instance& instance() const { return *jsfx::asJsfx (plugin.get()); }
    double var (const char* name) const { return ysfx_read_var (jsfx::effect (instance()), name); }
    float process (float in) const // one block; its last left sample
    {
        juce::AudioBuffer<float> buffer (2, 256);
        juce::MidiBuffer midi;
        for (int ch = 0; ch < 2; ++ch)
            juce::FloatVectorOperations::fill (buffer.getWritePointer (ch), in, 256);
        plugin->processBlock (buffer, midi);
        return buffer.getSample (0, 255);
    }
    void open (float scale = 1.0f)
    {
        panel.reset (plugin->createEditor());
        require (panel != nullptr, "no editor");
        display = jsfxPanelDisplay (*panel);
        if (display != nullptr)
            display->setShownForTest (true, scale);
    }
    void close()
    {
        display = nullptr;
        panel = nullptr;
    }
    bool until (const std::function<bool()>& done, int milliseconds = 8000) const
    {
        const auto start = juce::Time::getMillisecondCounter();
        while (! done())
        {
            if (juce::Time::getMillisecondCounter() - start > (std::uint32_t) milliseconds)
                return false;
            if (display != nullptr)
                display->pumpForTest();
            JsfxDisplay::pumpLeftBehindForTest();
            juce::Thread::sleep (3);
        }
        return true;
    }
    bool frames (int more) const // that many more, each with what came before it
    {
        const auto from = display->status().frames;
        return until ([this, from, more] { return display->status().frames >= from + more; });
    }
    void mouse (float x, float y, int buttons, void (juce::Component::*what) (const juce::MouseEvent&)) const
    {
        const juce::ModifierKeys mods (buttons);
        const juce::Point<float> at (x, y);
        const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), at, mods, juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                                  juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY, display, display,
                                  juce::Time::getCurrentTime(), at, juce::Time::getCurrentTime(), 1, false);
        (display->*what) (e);
    }
};

Script load (const juce::File& file, const char* text)
{
    if (text != nullptr)
        safewrite::replaceWithText (file, text);
    JsfxPluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, file.getFullPathName());
    require (! found.isEmpty(), file.getFileName() + " is not listed");
    Script s;
    juce::String error;
    s.plugin = format.createInstanceFromDescription (*found[0], 48000.0, 256, error);
    require (s.plugin != nullptr, file.getFileName() + ": " + error);
    preparePlugin (*s.plugin, 48000.0, 256);
    return s;
}

void save (const juce::Image& image, const juce::File& file)
{
    file.deleteFile();
    juce::FileOutputStream out (file);
    if (out.openedOk())
        juce::PNGImageFormat().writeImageToStream (image, out);
}

bool alike (juce::Colour a, juce::Colour b)
{
    return std::abs (a.getRed() - b.getRed()) <= 2 && std::abs (a.getGreen() - b.getGreen()) <= 2 && std::abs (a.getBlue() - b.getBlue()) <= 2;
}

void check (const juce::File& folder, const juce::File& temp, juce::StringArray& notes)
{
    using C = juce::Component;
    constexpr int left = juce::ModifierKeys::leftButtonModifier, right = juce::ModifierKeys::rightButtonModifier;
    const juce::Colour ground (0x10, 0x20, 0x40), red (255, 0, 0), green (0, 255, 0);

    // 1. a script with a display alone opens on it, at its size, and draws
    {
        auto s = load (temp.getChildFile ("lynx_test_display.jsfx"), displayScript);
        s.open();
        require (s.display != nullptr, "a script with only @gfx has no display (an empty window)");
        require (s.panel->isResizable() && s.display->getWidth() == 320 && s.display->getHeight() == 200,
                 "the display is " + juce::String (s.display->getWidth()) + "x" + juce::String (s.display->getHeight()) + ", not 320x200");
        require (s.frames (2), "the display draws nothing");
        auto image = s.display->picture();
        save (image, folder.getChildFile ("jsfx-display-1x.png"));
        require (image.getWidth() == 320 && image.getHeight() == 200, "the picture's size");
        require (alike (image.getPixelAt (5, 5), ground), "the background is " + image.getPixelAt (5, 5).toString());
        require (alike (image.getPixelAt (11, 11), red) && alike (image.getPixelAt (59, 49), red) && alike (image.getPixelAt (61, 30), ground), "the rectangle");
        require (alike (image.getPixelAt (150, 190), green) && alike (image.getPixelAt (170, 190), ground), "the bar at half the level");
        // the text: ink in its box, none around it; as wide as the script was told
        const auto w = juce::roundToInt (s.var ("textw")), h = juce::roundToInt (s.var ("texth"));
        auto ink = 0, spill = 0;
        for (int y = 0; y < 60; ++y)
            for (int x = 64; x < 320; ++x)
                if (! alike (image.getPixelAt (x, y), ground))
                    ++(x >= 98 && x < 100 + w + 2 && y >= 10 && y < 10 + h ? ink : spill);
        require (w > 40 && w < 80 && h >= 20 && h <= 30 && ink > 100 && spill == 0,
                 "the text: " + juce::String (w) + "x" + juce::String (h) + ", " + juce::String (ink) + " pixels, " + juce::String (spill) + " outside its box");

        // 2. the mouse: a drag on the bar moves the slider, the parameter and the sound
        require (std::abs (s.process (0.5f) - 0.25f) < 1.0e-6f, "the level before");
        s.mouse (80, 190, left, &C::mouseDown);
        s.mouse (240, 190, left, &C::mouseDrag);
        require (s.until ([&] { return std::abs (s.plugin->getParameters()[0]->getValue() - 0.75f) < 1.0e-4f; }), "a drag on the display does not reach the parameter ("
                     + juce::String (s.plugin->getParameters()[0]->getValue()) + ")");
        s.mouse (240, 190, left, &C::mouseUp);
        require (std::abs (s.process (0.5f) - 0.375f) < 1.0e-4f, "the drag does not reach the sound");
        require (s.until ([&] { const auto p = s.display->picture(); return alike (p.getPixelAt (230, 190), green) && alike (p.getPixelAt (250, 190), ground); }), "the bar did not follow");
        // a click shorter than a frame is a click; the place it was pressed at is the script's
        require (s.frames (2), "frames after the drag");
        const auto presses = s.var ("presses");
        for (int i = 0; i < 3; ++i)
        {
            s.mouse (30.0f + (float) i, 30, left, &C::mouseDown);
            s.mouse (31.0f + (float) i, 30, left, &C::mouseUp);
        }
        require (s.until ([&] { return s.var ("presses") == presses + 3; }), "three quick clicks are " + juce::String (s.var ("presses") - presses));
        require (s.var ("pressx") == 32.0, "a click's place: " + juce::String (s.var ("pressx")));
        juce::MouseWheelDetails wheel {};
        wheel.deltaY = 0.25f;
        s.display->mouseWheelMove (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), {}, {}, 0, 0, 0, 0, 0, s.display, s.display, {}, {}, {}, 1, false), wheel);
        require (s.until ([&] { return s.var ("wheel") == 128.0; }), "the wheel: " + juce::String (s.var ("wheel")));
        // a menu: the script waits for it, the host does not
        s.display->menuForTest = [] (const juce::String& spec) { return spec == "One|!Two|>More|<Three" ? 3 : -1; };
        s.mouse (30, 30, right, &C::mouseDown);
        s.mouse (30, 30, right, &C::mouseUp);
        require (s.until ([&] { return s.var ("chosen") == 3.0; }), "the menu's choice: " + juce::String (s.var ("chosen")));
        // keys: the script reads them; Space and Esc stay LYNX's too
        require (s.display->keyPressed (juce::KeyPress ('g', {}, 'g')), "a key the script reads goes on to LYNX");
        require (s.until ([&] { return s.var ("key") == 'g'; }), "a key: " + juce::String (s.var ("key")));
        require (! s.display->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey, {}, ' ')) && ! s.display->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)), "Space and Esc go on to LYNX");

        // 3. files: one outside the JSFX folders is refused, one dropped on the display is read, by this instance only
        const auto number = temp.getChildFile ("lynx test numbers.txt");
        safewrite::replaceWithText (number, "42\n");
        s.display->filesDropped ({ number.getFullPathName() }, 10, 10);
        require (s.until ([&] { return s.var ("drops") == 1.0 && s.var ("got") != 0.0; }), "a dropped file does not arrive");
        require (s.var ("got") == 42.0, "a dropped file reads " + juce::String (s.var ("got")));
        require (! jsfx::mayRead (number), "(test) the file lies in an allowed folder");

        // 4. hidden: nothing runs
        s.display->setShownForTest (false);
        juce::Thread::sleep (60);
        const auto resting = s.display->status().frames;
        juce::Thread::sleep (200);
        require (s.display->status().frames == resting, "a hidden display goes on drawing");
        // the sliders instead, and back
        jsfxPanelShowDisplay (*s.panel, false);
        require (jsfxPanelRowsShown (*s.panel, true) == 1 && ! s.display->isVisible(), "\"Sliders\" lists the hidden slider");
        jsfxPanelShowDisplay (*s.panel, true);
        require (s.display->isVisible() && s.display->getWidth() == 320 && s.display->getHeight() == 200, "back on the display at its size");

        // 5. the state: saved and loaded, the display shows it; the dropped file's permission is not in it
        juce::MemoryBlock state;
        s.plugin->getStateInformation (state);
        require (! state.toString().contains ("numbers"), "the state names the dropped file");
        auto t = load (temp.getChildFile ("lynx_test_display.jsfx"), nullptr);
        t.plugin->setStateInformation (state.getData(), (int) state.getSize());
        t.open();
        require (t.until ([&] { const auto p = t.display->picture(); return p.isValid() && alike (p.getPixelAt (230, 190), green) && alike (p.getPixelAt (250, 190), ground); }), "a restored level is not on the display");
        t.close();

        // a second script asks for that same file by its path
        auto text = juce::String ("desc:LYNX test - asks for a file\n@gfx 200 100\n!asked ? (asked = 1; h = file_open(\"PATH\"); got = h > 0 ? 1 : -1; h > 0 ? file_close(h));\n")
                        .replace ("PATH", number.getFullPathName().replaceCharacter ('\\', '/'));
        auto u = load (temp.getChildFile ("lynx_test_asks.jsfx"), text.toRawUTF8());
        u.open();
        require (u.until ([&] { return u.var ("got") != 0.0; }) && u.var ("got") == -1.0, "a file nobody dropped on this script was opened");
        require (jsfxPanelNote (*u.panel).contains (number.getFileName()), "the panel does not say which file: " + jsfxPanelNote (*u.panel));
        u.display->filesDropped ({ number.getFullPathName() }, 1, 1);
        require (jsfxPanelNote (*u.panel).isEmpty(), "the line stays after the drop: " + jsfxPanelNote (*u.panel));
    }

    // 6. scales: a script that asks for the display's pixels gets them, another is drawn at its own size
    {
        auto s = load (temp.getChildFile ("lynx_test_sharp.jsfx"), sharpScript);
        s.open (2.0f);
        require (s.frames (2), "the sharp display draws nothing");
        const auto image = s.display->picture();
        require (image.getWidth() == 2 * s.display->getWidth() && image.getHeight() == 2 * s.display->getHeight() && s.var ("seen") == 2.0,
                 "at 200 % its picture is " + juce::String (image.getWidth()) + "x" + juce::String (image.getHeight()));
        const auto half = s.display->getWidth();
        require (image.getPixelAt (half - 1, 10) == juce::Colours::white && image.getPixelAt (half, 10) == juce::Colours::black, "the edge between white and black");
        auto t = load (temp.getChildFile ("lynx_test_display.jsfx"), nullptr);
        t.open (2.0f);
        require (t.frames (2) && t.display->picture().getWidth() == t.display->getWidth(), "a script that does not ask for it draws at 200 %");
        // a window made larger
        t.panel->setSize (700, 500);
        const auto w = t.display->getWidth(), h = t.display->getHeight();
        require (w == 700 && t.until ([&] { const auto p = t.display->picture(); return p.getWidth() == w && p.getHeight() == h && alike (p.getPixelAt (5, h - 5), green); }), "a larger window");
    }

    // 6b. a mirrored source past the picture's edge: nothing from in front of the picture's memory
    {
        auto s = load (temp.getChildFile ("lynx_test_mirror.jsfx"), mirrorScript);
        s.open();
        require (s.frames (2), "the mirrored pictures draw nothing");
        const auto image = s.display->picture();
        require (alike (image.getPixelAt (10, 5), green) && alike (image.getPixelAt (105, 10), green), "a mirrored picture is not drawn");
        auto strays = 0;
        for (int i = 20; i < 80; ++i)
            for (int k = 0; k < 32; ++k)
                strays += (alike (image.getPixelAt (k, i), red) ? 0 : 1) + (alike (image.getPixelAt (100 + i, k), red) ? 0 : 1);
        require (strays == 0, juce::String (strays) + " pixels from outside a mirrored picture");
        for (int x = 40; x < 80; ++x)
            for (int y = 0; y < 20; ++y)
                require (alike (image.getPixelAt (x, y), juce::Colours::black), "a new picture is not empty at " + juce::String (x) + ", " + juce::String (y) + ": " + image.getPixelAt (x, y).toString());
    }

    // 6c. the wheel (issue #457): in the display always the script's; on the slider list the slider's without Ctrl too while the
    // whole list is in the window, else "Only with Ctrl held" scrolls it; "Never" stays never
    {
        const juce::ScopedValueSetter<int> mode (knobwheel::mode(), knobwheel::always);
        ui::installSliderContract();
        auto now = juce::Time::currentTimeMillis();
        const juce::MouseWheelDetails notch { 0.0f, (float) -ui::wheelNotchSize(), false, false, false };
        const juce::ModifierKeys plain, ctrl (juce::ModifierKeys::ctrlModifier);
        auto script = juce::String ("desc:LYNX test - wheel\n");
        const auto sliders = [&script] (int from, int to) {
            for (int i = from; i <= to; ++i)
                script << "slider" << i << ":50<0,100,1>Value " << i << "\n";
        };
        sliders (1, 3);
        const auto few = script + "@gfx 200 100\nmouse_wheel != 0 ? (turned += mouse_wheel; mouse_wheel = 0);\nseen += 1;\n";
        sliders (4, 60);
        const auto many = script + "@sample\nspl0 = 0;\n";

        auto s = load (temp.getChildFile ("lynx_test_wheel.jsfx"), few.toRawUTF8());
        s.open();
        for (const auto m : { knobwheel::withCtrl, knobwheel::never, knobwheel::always })
        {
            knobwheel::mode() = m;
            const auto before = s.var ("turned");
            ui::sendWheelForTests (*s.display, { 20.0f, 20.0f }, now += 1000, notch, plain);
            require (s.until ([&] { return s.var ("turned") != before; }), "the wheel over the display does not reach the script, setting " + juce::String (m));
        }

        struct List
        {
            juce::Slider* bar = nullptr;
            juce::Viewport* view = nullptr;
            void find (juce::Component& c)
            {
                if (auto* v = dynamic_cast<juce::Viewport*> (&c); v != nullptr && view == nullptr) view = v;
                if (auto* b = dynamic_cast<juce::Slider*> (&c); b != nullptr && bar == nullptr) bar = b;
                for (auto* child : c.getChildren()) find (*child);
            }
        };
        const auto wheel = [&] (juce::AudioProcessorEditor& panel, int m, juce::ModifierKeys mods) { // { the slider turned, the list scrolled }
            List list;
            list.find (panel);
            require (list.bar != nullptr && list.view != nullptr, "no slider list");
            list.view->setViewPosition (0, 0);
            list.bar->setValue (0.5, juce::sendNotificationSync);
            knobwheel::mode() = m;
            auto* target = list.bar->getNumChildComponents() > 0 ? list.bar->getChildComponent (0) : list.bar; // (its value box covers it)
            ui::sendWheelForTests (*target, { 20.0f, 5.0f }, now += 1000, notch, mods);
            return juce::String (list.bar->getValue() != 0.5 ? "turns" : "stays") + (list.view->getViewPositionY() != 0 ? ", scrolls" : "");
        };
        const auto expect = [&] (juce::AudioProcessorEditor& panel, const char* what, int m, juce::ModifierKeys mods, const char* wanted) {
            const auto got = wheel (panel, m, mods);
            require (got == wanted, juce::String (what) + ", setting " + juce::String (m) + (mods.isCtrlDown() ? ", Ctrl" : "") + ": " + got + ", not " + wanted);
        };
        jsfxPanelShowDisplay (*s.panel, false);
        wheel (*s.panel, knobwheel::always, plain); // (the first event only makes the slider LYNX's)
        expect (*s.panel, "a list that fits", knobwheel::always, plain, "turns");
        expect (*s.panel, "a list that fits", knobwheel::withCtrl, plain, "turns");
        expect (*s.panel, "a list that fits", knobwheel::withCtrl, ctrl, "turns");
        expect (*s.panel, "a list that fits", knobwheel::never, plain, "stays");
        s.panel->setSize (s.panel->getWidth(), 120); // the same list in a window too small for it
        expect (*s.panel, "a list in a small window", knobwheel::withCtrl, plain, "stays, scrolls");

        auto l = load (temp.getChildFile ("lynx_test_wheel_long.jsfx"), many.toRawUTF8());
        l.open();
        wheel (*l.panel, knobwheel::always, plain);
        expect (*l.panel, "a long list", knobwheel::withCtrl, plain, "stays, scrolls");
        expect (*l.panel, "a long list", knobwheel::withCtrl, ctrl, "turns");
        expect (*l.panel, "a long list", knobwheel::never, plain, "stays, scrolls");
        expect (*l.panel, "a long list", knobwheel::never, ctrl, "stays"); // (a list does not scroll while Ctrl is down)
    }

    // 7. a display that never ends: stopped, the sound untouched, nothing locked
    {
        const auto file = temp.getChildFile ("lynx_test_endless.jsfx");
        auto s = load (file, endlessScript);
        const auto sound = s.process (0.0f);
        require (sound == (float) (136.0 / 1000.0), "the function's sound: " + juce::String (sound, 6)); // (1 + ... + 16)
        // the sound's code has no stop check in it: with the switch off, @sample's loops still run
        ysfx_lynx_stop_gfx (jsfx::effect (s.instance()), true);
        require (s.process (0.0f) == sound, "stopping the display changed the sound");
        ysfx_lynx_stop_gfx (jsfx::effect (s.instance()), false);
        s.open();
        s.display->setTimeLimit (300);
        const auto start = juce::Time::getMillisecondCounterHiRes();
        require (s.until ([&] { return s.var ("frames") == 1.0; }), "the endless display did not start");
        for (int i = 0; i < 20; ++i)
            require (s.process (0.0f) == sound, "the sound beside an endless display");
        juce::MemoryBlock state;
        s.plugin->getStateInformation (state); // saving does not wait for it
        s.plugin->setStateInformation (state.getData(), (int) state.getSize());
        require (s.until ([&] { return s.display->status().stopped; }), "an endless display was not stopped");
        const auto took = juce::Time::getMillisecondCounterHiRes() - start;
        require (took < 4000.0, "stopping it took " + juce::String (took, 0) + " ms");
        notes.add ("an endless display stopped after " + juce::String (took, 0) + " ms");
        require (s.process (0.0f) == sound, "the sound after the stop");
        s.display->pumpForTest(); // ("Try again")
        save (s.panel->createComponentSnapshot (s.panel->getLocalBounds(), true), folder.getChildFile ("jsfx-display-stopped.png"));
        // "Try again" once the script lets it end
        jsfx::setSliderValue (s.instance(), 0, 0.0);
        s.process (0.0f);
        s.display->restart();
        require (s.frames (3) && ! s.display->status().stopped, "\"Try again\" does not start it");

        // closing the window, saving and removing the plugin in the middle of a frame
        for (int i = 0; i < 3; ++i)
        {
            auto t = load (file, nullptr);
            t.open();
            t.display->setTimeLimit (300);
            require (t.until ([&] { return t.var ("frames") >= 1.0; }), "the endless display did not start again");
            const auto before = juce::Time::getMillisecondCounterHiRes();
            t.close();
            const auto closing = juce::Time::getMillisecondCounterHiRes() - before;
            require (closing < 700.0, "closing it in the middle of a frame took " + juce::String (closing, 0) + " ms");
            if (i == 0)
                notes.add ("closed in the middle of a frame in " + juce::String (closing, 0) + " ms");
            t.plugin->getStateInformation (state);
            require (t.process (0.0f) == sound, "the sound after the window closed");
            if (i == 1)
            {
                t.open(); // and opened again at once
                t.display->setTimeLimit (300);
                require (t.until ([&] { return t.var ("frames") >= 2.0; }), "the display after closing it in the middle");
                t.close();
            }
            t.plugin = nullptr;
        }
        require (s.until ([] { return JsfxDisplay::leftBehind() == 0; }), "a closed endless display goes on for ever");
    }

   #if LYNX_JSFX_TEST_HOOKS
    // 7a. a frame that takes too long and ends by itself just after the watch-dog decided to stop it: nothing is stopped, and
    // the frames after it run with their loops on
    {
        auto s = load (temp.getChildFile ("lynx_test_moment.jsfx"),
                       "desc:LYNX test - moment\n@gfx 200 100\n"
                       "long == 0 ? (long = 1; t = time_precise(); loop(1000000, time_precise() - t < 2 ? loop(1000, k += 1);););\n"
                       "n = 0; loop(100, n += 1); n < 100 ? cut += 1;\nseen += 1;\n");
        auto decided = 0, before = 0;
        jsfxStopDecidedHook() = [&] {
            if (++decided > 1)
                return;
            before = s.display->status().frames;
            for (const auto from = juce::Time::getMillisecondCounter(); s.display->status().frames == before && juce::Time::getMillisecondCounter() - from < 20000;)
                juce::Thread::sleep (2);
        };
        const juce::ScopeGuard noHook { [] { jsfxStopDecidedHook() = nullptr; } };
        s.open();
        s.display->setTimeLimit (100);
        require (s.until ([&] { return decided > 0; }, 20000), "the watch-dog never decided to stop the long frame");
        require (s.display->status().frames > before, "the long frame did not end while the watch-dog was held");
        s.until ([&] { return s.display->status().stopped || s.var ("seen") >= 6.0; }, 10000);
        const auto stopped = s.display->status().stopped;
        const auto cut = juce::roundToInt (s.var ("cut")), seen = juce::roundToInt (s.var ("seen"));
        require (! stopped && cut == 0 && seen >= 6, "a frame that ended by itself was stopped afterwards: display stopped " + juce::String (stopped ? 1 : 0)
                                                         + ", " + juce::String (cut) + " of " + juce::String (seen) + " frames without their loops");
        notes.add ("LYNX-JSFX-TEST-HOOKS: a frame that ended by itself was left alone, " + juce::String (seen) + " frames");
    }
   #endif

    // 7b. a display that waits for ever, without computing: not stopped as an endless one, and nothing waits with it
    {
        const auto file = temp.getChildFile ("lynx_test_waiting.jsfx");
        safewrite::replaceWithText (temp.getChildFile ("waiting.txt"), "1");
        juce::WaitableEvent go (true);
        std::atomic<int> waiting { 0 };
        auto s = load (file, waitingScript);
        jsfx::fileHookForTest() = [&] { ++waiting, go.wait(), --waiting; };
        const juce::ScopeGuard back { [&] {
            go.signal();
            for (int i = 0; i < 1000 && JsfxDisplay::leftBehind() + waiting.load() > 0; ++i)
                juce::Thread::sleep (5);
            jsfx::fileHookForTest() = {};
        } };
        s.open();
        s.display->setTimeLimit (100);
        require (s.until ([&] { return waiting.load() == 1; }), "the display does not open its file");
        const auto until = juce::Time::getMillisecondCounter() + 500;
        s.until ([&] { return juce::Time::getMillisecondCounter() > until; });
        require (! s.display->status().stopped, "a display that waits was stopped as an endless one");
        const auto before = juce::Time::getMillisecondCounterHiRes();
        s.close();
        const auto closing = juce::Time::getMillisecondCounterHiRes() - before;
        require (s.process (0.0f) == 0.25f, "the sound beside a waiting display");
        juce::MemoryBlock state;
        s.plugin->getStateInformation (state);
        s.open(); // (again, while the first one still waits: its thread waits for that one)
        const auto shortly = juce::Time::getMillisecondCounter() + 100;
        s.until ([&] { return juce::Time::getMillisecondCounter() > shortly; });
        require (waiting.load() == 1, "two displays of one plugin draw at once");
        s.close();
        s.plugin = nullptr;
        const auto all = juce::Time::getMillisecondCounterHiRes() - before;
        require (JsfxDisplay::leftBehind() == 1, juce::String (JsfxDisplay::leftBehind()) + " threads left behind, not 1");
        require (closing < 700.0 && all < 2000.0, "closing a waiting display took " + juce::String (closing, 0) + " / " + juce::String (all, 0) + " ms");
        notes.add ("a waiting one closed in " + juce::String (closing, 0) + " ms");
        go.signal();
        for (int i = 0; i < 1000 && JsfxDisplay::leftBehind() > 0; ++i)
            juce::Thread::sleep (5);
        require (JsfxDisplay::leftBehind() == 0, "the threads left behind do not end");
    }

    // 8. a display that does not compile costs the display only
    {
        auto s = load (temp.getChildFile ("lynx_test_broken.jsfx"), brokenScript);
        require (std::abs (s.process (0.5f) - 0.125f) < 1.0e-6f, "the sound of a script with a broken display");
        s.open();
        require (s.display == nullptr && jsfxPanelRowsShown (*s.panel) == 1 && jsfxPanelNote (*s.panel).isNotEmpty(), "a broken display: its slider and the reason");
    }

   #if JUCE_WINDOWS
    // 8b. a real window: under another one the display draws nothing, also when it opens there, and goes on once it is free
    {
        struct Cover final : juce::Component
        {
            Cover() { setOpaque (true); }
            void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::darkgrey); }
        };
        const auto run = [] (int ms) {
            for (const auto from = juce::Time::getMillisecondCounter(); juce::Time::getMillisecondCounter() - from < (std::uint32_t) ms;)
            {
                for (int m = 0; m < 1000 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++m) {}
                juce::Thread::sleep (4);
            }
        };
        auto s = load (temp.getChildFile ("lynx_test_covered.jsfx"), "desc:LYNX test - covered\n@gfx 200 100\nseen += 1;\n");
        s.panel.reset (s.plugin->createEditor());
        s.display = jsfxPanelDisplay (*s.panel);
        require (s.display != nullptr, "no display to cover");
        Cover cover;
        for (juce::Component* c : { (juce::Component*) s.panel.get(), (juce::Component*) &cover })
        {
            c->setAlwaysOnTop (true); // (nothing of the machine's own in between)
            c->setTopLeftPosition (120, 120);
        }
        cover.setBounds (60, 60, s.panel->getWidth() + 120, s.panel->getHeight() + 120);
        const auto framesIn = [&] (int ms) {
            const auto before = s.display->status().frames;
            run (ms);
            return s.display->status().frames - before;
        };
        cover.addToDesktop (0);
        s.panel->addToDesktop (0);
        s.panel->setVisible (true);
        cover.setVisible (true);
        cover.toFront (false);
        run (600);
        const auto under = framesIn (1000);
        cover.setVisible (false);
        run (600);
        const auto open = framesIn (1000);
        cover.setVisible (true);
        cover.toFront (false);
        run (600);
        const auto again = framesIn (1000);
        require (under == 0 && open >= 5 && again == 0,
                 "a covered display: " + juce::String (under) + " frames under a window, " + juce::String (open) + " free, " + juce::String (again) + " covered again");
    }
   #endif

   #if JUCE_WINDOWS || JUCE_LINUX
    // 8c. a real window that is hidden or minimised draws nothing and goes on when it comes back, also when it opens minimised
    if (! juce::Desktop::getInstance().getDisplays().displays.isEmpty()) // (Linux without an X server: no windows)
    {
        const auto run = [] (int ms) {
            for (const auto from = juce::Time::getMillisecondCounter(); juce::Time::getMillisecondCounter() - from < (std::uint32_t) ms;)
            {
                for (int m = 0; m < 1000 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++m) {}
                juce::Thread::sleep (4);
            }
        };
        auto s = load (temp.getChildFile ("lynx_test_window.jsfx"), "desc:LYNX test - window\n@gfx 200 100\nseen += 1;\n");
        const auto framesIn = [&] (int ms) {
            const auto before = s.display->status().frames;
            run (ms);
            return s.display->status().frames - before;
        };
        const auto away = [&] (const char* what) {
            run (600);
            const auto n = framesIn (1000);
            require (n == 0, juce::String (what) + " window: " + juce::String (n) + " frames");
        };
        const auto back = [&] (const char* what) {
            run (600);
            const auto n = framesIn (1000);
            require (n >= 5, juce::String ("a window that was ") + what + " and is back: " + juce::String (n) + " frames");
        };
        const auto openWindow = [&] (bool minimised) {
            s.close();
            s.panel.reset (s.plugin->createEditor());
            s.display = jsfxPanelDisplay (*s.panel);
            require (s.display != nullptr, "no display for a window");
            s.panel->setAlwaysOnTop (true);
            s.panel->setTopLeftPosition (120, 120);
            s.panel->addToDesktop (0);
            if (minimised)
                s.panel->getPeer()->setMinimised (true);
            s.panel->setVisible (true);
        };
        openWindow (false);
        back ("opened");
        s.panel->setVisible (false);
        away ("a hidden");
        s.panel->setVisible (true);
        back ("hidden");
        s.panel->getPeer()->setMinimised (true);
        run (600);
        if (s.panel->getPeer()->isMinimised()) // (an X server without a window manager minimises nothing)
        {
            away ("a minimised");
            s.panel->getPeer()->setMinimised (false);
            back ("minimised");
            juce::Logger::writeToLog ("jsfx display: minimised and restored");
        }
       #if JUCE_WINDOWS
        else
            require (false, "the window was not minimised");
        openWindow (true);
        run (300);
        require (s.panel->getPeer()->isMinimised(), "the window did not open minimised");
        away ("an opened minimised");
        s.panel->getPeer()->setMinimised (false);
        back ("opened minimised");
        // its window belongs to LYNX's main window, and that one is minimised: Windows hides the script's window then. What the
        // display does meanwhile is only written down (drawing on costs time but is not wrong); afterwards it has to draw
        {
            struct Main final : juce::Component
            {
                Main() { setOpaque (true); }
                void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::darkblue); }
            };
            openWindow (false);
            Main main;
            main.setBounds (40, 40, 800, 600);
            main.addToDesktop (juce::ComponentPeer::windowAppearsOnTaskbar | juce::ComponentPeer::windowHasMinimiseButton);
            main.setVisible (true);
            {
                const juce::Component::SafePointer<juce::Component> was (mainWindowComponent());
                const juce::ScopeGuard restore { [was] { setMainWindowForOwnership (was.getComponent()); } };
                setMainWindowForOwnership (&main);
                keepAboveMainWindow (*s.panel);
            }
            back ("given to a main window");
            main.getPeer()->setMinimised (true);
            run (600);
            require (main.getPeer()->isMinimised(), "the main window was not minimised");
            notes.add ("with the main window minimised " + juce::String (framesIn (1000)) + " frames a second");
            main.getPeer()->setMinimised (false);
            back ("away with its main window");
            s.close(); // (before its owner goes)
        }
       #endif
        s.close();
    }
   #endif

    // 9. pictures: 512 MB together, and damaged or oversized files are refused
    {
        // (the folder is the open project's here, or the script could not read there at all: good.png proves it can)
        jsfx::setProjectFolder (temp);
        const juce::ScopeGuard back { [] { jsfx::setProjectFolder ({}); } };
        save (juce::Image (juce::Image::ARGB, 32, 32, true, juce::SoftwareImageType()), temp.getChildFile ("good.png"));
        // a progressive JPEG whose last blocks are still in the reader's bit buffer at the end of a scan (stb_image 2.34 refused it)
        juce::MemoryBlock jpeg;
        jpeg.loadFromHexString (
            "ffd8ffdb00430050373c463c32504641465a55505f78c882786e6e78f5afb991c8ffffffffffffffffffffffffffffffffffffffffffffffffffffff"
            "ffffffffffffffffffffffffc2000b080010001001011100ffc40014000100000000000000000000000000000003ffda00080101000000016251ffc4"
            "0014100100000000000000000000000000000020ffda00080101000105021fffc40014100100000000000000000000000000000020ffda0008010100"
            "063f021fffc40017100100030000000000000000000000000000104171ffda0008010100013f215c63ffda0008010100000010ff00ffc4001c100002"
            "010501000000000000000000000001110021315161f041ffda0008010100013f1081e0c9bfa3bb7086684192c3ec5353ffd9");
        temp.getChildFile ("music.opus").replaceWithText ("OggS");
        temp.getChildFile ("progressive.jpg").replaceWithData (jpeg.getData(), jpeg.getSize());
        juce::MemoryBlock cut;
        temp.getChildFile ("good.png").loadFileAsData (cut);
        temp.getChildFile ("damaged.png").replaceWithData (cut.getData(), cut.getSize() / 2);
        // a header of 60000 x 60000 pixels
        juce::MemoryBlock png;
        {
            juce::MemoryOutputStream out (png, false);
            const unsigned char head[] = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10, 0, 0, 0, 13, 'I', 'H', 'D', 'R', 0, 0, 0xea, 0x60, 0, 0, 0xea, 0x60, 8, 6, 0, 0, 0, 0, 0, 0, 0,
                                           0, 0, 0, 4, 'I', 'D', 'A', 'T', 0x78, 0x9c, 3, 0, 0, 0, 0, 0 };
            out.write (head, sizeof head);
        }
        temp.getChildFile ("huge.png").replaceWithData (png.getData(), png.getSize());
        auto s = load (temp.getChildFile ("lynx_test_greedy.jsfx"), greedyScript);
        s.open();
        require (s.until ([&] { return s.var ("huge") != 0.0; }), "the pictures' test did not end");
        require (s.var ("ok") == 2.0 && s.var ("small") == 1.0, "pictures of 256 MB each: " + juce::String (s.var ("ok")) + " made, then a small one: " + juce::String (s.var ("small")));
        require (s.var ("good") == 8.0, "a picture beside the script does not load");
        require (jsfxPanelNote (*s.panel).contains ("can't read music.opus"), "the panel does not name the audio file the script can't read: " + jsfxPanelNote (*s.panel));
        require (s.var ("progressive") == 9.0, "a progressive JPEG does not load");
        require (s.var ("missing") == -1.0 && s.var ("damaged") == -1.0 && s.var ("huge") == -1.0, "a missing, a damaged or a huge picture was opened");
    }
}
} // namespace

namespace
{
void tone (juce::AudioBuffer<float>& buffer, double& phase)
{
    for (int k = 0; k < buffer.getNumSamples(); ++k, phase += 0.05)
        buffer.setSample (0, k, 0.4f * (float) std::sin (phase)), buffer.setSample (1, k, 0.3f * (float) std::sin (phase * 0.31));
}

// memory (MB) and threads of this process (Linux; 0 elsewhere)
std::pair<int, int> usage()
{
   #if defined (__GLIBC__)
    malloc_trim (0); // (what is freed, but kept by the allocator, is no use of ours)
   #endif
    juce::StringArray lines;
    lines.addLines (juce::File ("/proc/self/status").loadFileAsString());
    auto megabytes = 0, threads = 0;
    for (const auto& l : lines)
    {
        if (l.startsWith ("RssAnon:")) megabytes = l.retainCharacters ("0123456789").getIntValue() / 1024;
        if (l.startsWith ("Threads:")) threads = l.retainCharacters ("0123456789").getIntValue();
    }
    return { megabytes, threads };
}

juce::StringArray openings (const juce::StringArray& files)
{
    juce::StringArray out;
    juce::Random random (193);
    for (int round = 0; round < 3; ++round)
    {
        auto opened = 0, slowest = 0;
        juce::String slowestName;
        for (const auto& f : files)
        {
            try
            {
                auto s = load (juce::File (f), nullptr);
                double phase = 0;
                for (int k = 0; k < 2; ++k)
                {
                    s.open (k == 0 ? 1.0f : 1.5f);
                    ++opened;
                    for (int step = random.nextInt (4); step >= 0; --step)
                    {
                        juce::AudioBuffer<float> buffer (2, 256);
                        juce::MidiBuffer midi;
                        tone (buffer, phase);
                        s.plugin->processBlock (buffer, midi);
                        if (s.display != nullptr)
                            s.display->pumpForTest();
                        juce::Thread::sleep (random.nextInt (12));
                        if (random.nextBool())
                            jsfxPanelShowDisplay (*s.panel, random.nextBool());
                        if (random.nextInt (4) == 0)
                            s.panel->setSize (300 + random.nextInt (900), 200 + random.nextInt (600));
                    }
                    const auto start = juce::Time::getMillisecondCounterHiRes();
                    s.close();
                    if (const auto ms = (int) (juce::Time::getMillisecondCounterHiRes() - start); ms > slowest)
                        slowest = ms, slowestName = juce::File (f).getFileName();
                    JsfxDisplay::pumpLeftBehindForTest();
                   #if JUCE_LINUX || JUCE_WINDOWS
                    for (int m = 0; m < 1000 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++m) {} // (else they pile up)
                   #endif
                }
            }
            catch (const std::exception& e)
            {
                if (round == 0)
                    out.add (juce::File (f).getFileName() + "\t" + juce::String::fromUTF8 (e.what()));
            }
        }
        for (int k = 0; k < 6000 && JsfxDisplay::leftBehind() > 0; ++k)
        {
            JsfxDisplay::pumpLeftBehindForTest();
            juce::Thread::sleep (5);
        }
        JsfxDisplay::pumpLeftBehindForTest();
        const auto [megabytes, threads] = usage();
        out.add ("round " + juce::String (round + 1) + ": " + juce::String (opened) + " openings, then " + juce::String (megabytes) + " MB and " + juce::String (threads)
                 + " threads; the slowest closing " + juce::String (slowest) + " ms (" + slowestName + ")");
    }
    return out;
}

// where memory goes: the script alone loaded and removed, its display opened again and again beside it, both together
juce::StringArray memory (const juce::StringArray& files)
{
    juce::StringArray out;
    const auto settle = [] {
        for (int k = 0; k < 6000 && JsfxDisplay::leftBehind() > 0; ++k)
        {
            JsfxDisplay::pumpLeftBehindForTest();
            juce::Thread::sleep (5);
        }
        JsfxDisplay::pumpLeftBehindForTest();
       #if JUCE_LINUX || JUCE_WINDOWS
        for (int m = 0; m < 1000 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++m) {}
       #endif
        juce::String now (usage().first);
       #if defined (__GLIBC_PREREQ) // (other systems do not know the macro: not in one condition with its use)
        #if __GLIBC_PREREQ (2, 33)
        const auto info = mallinfo2();
        now << " (" << juce::String ((double) (info.uordblks + info.hblkhd) / 1048576.0, 1) << ")";
        #endif
       #endif
        return now;
    };
    for (const auto& f : files)
        for (const auto* what : { "the script alone", "the display again, the plugin kept", "the plugin removed each time" })
        {
            const auto alone = what[4] == 's', keep = what[4] == 'd';
            juce::String line = juce::File (f).getFileName() + ", " + what + ": MB (in use) after every 20:";
            Script kept;
            if (keep)
                kept = load (juce::File (f), nullptr);
            for (int round = 0; round < 8; ++round)
            {
                for (int k = 0; k < 20; ++k)
                {
                    Script fresh;
                    if (! keep)
                        fresh = load (juce::File (f), nullptr);
                    auto& s = keep ? kept : fresh;
                    if (! alone)
                    {
                        s.open();
                        s.frames (2);
                        s.close();
                    }
                }
                line << " " << settle();
            }
            out.add (line);
        }
    return out;
}

// the processor time of the whole process with a script's window on the screen, on its slider list, hidden and closed (needs a
// real display; Linux)
juce::StringArray idle (const juce::StringArray& files)
{
    juce::StringArray out;
   #if JUCE_LINUX
    const auto percent = [] (int ms) {
        const auto used = [] {
            rusage u {};
            getrusage (RUSAGE_SELF, &u);
            return (double) (u.ru_utime.tv_sec + u.ru_stime.tv_sec) * 1000.0 + (double) (u.ru_utime.tv_usec + u.ru_stime.tv_usec) / 1000.0;
        };
        const auto run = [] (int time) {
            for (const auto until = juce::Time::getMillisecondCounter() + (std::uint32_t) time; juce::Time::getMillisecondCounter() < until;)
            {
                for (int m = 0; m < 1000 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++m) {}
                juce::Thread::sleep (4);
            }
        };
        run (1500);
        const auto from = used();
        run (ms);
        return juce::String ((used() - from) * 100.0 / ms, 2);
    };
    out.add ("no script: " + percent (6000) + " % of a core");
    for (const auto& f : files)
    {
        auto s = load (juce::File (f), nullptr);
        juce::String line = juce::File (f).getFileName() + ": loaded " + percent (6000);
        s.panel.reset (s.plugin->createEditor());
        s.display = jsfxPanelDisplay (*s.panel);
        s.panel->addToDesktop (0);
        s.panel->setVisible (true);
        const auto frames = [&s] { return s.display != nullptr ? s.display->status().frames : 0; };
        auto before = frames();
        line << ", on the screen " << percent (6000) << " (" << juce::String ((frames() - before) / 7.5, 1) << " frames a second)";
        jsfxPanelShowDisplay (*s.panel, false);
        percent (100);
        before = frames();
        line << ", slider list " << percent (6000) << " (" << (frames() - before) << " frames)";
        jsfxPanelShowDisplay (*s.panel, true);
        s.panel->setVisible (false);
        percent (100);
        before = frames();
        line << ", hidden " << percent (6000) << " (" << (frames() - before) << " frames)";
        s.close();
        line << ", closed " << percent (6000);
        out.add (line);
    }
    // all of them at once, in hidden windows: each display still looks five times a second whether its window is back
    {
        std::vector<Script> all;
        for (const auto& f : files)
            all.push_back (load (juce::File (f), nullptr));
        for (int round = 0; round < 3; ++round)
        {
            juce::String line = "all " + juce::String ((int) all.size()) + ": closed " + percent (10000);
            for (auto& s : all)
            {
                s.panel.reset (s.plugin->createEditor());
                s.display = jsfxPanelDisplay (*s.panel);
                s.panel->addToDesktop (0);
                s.panel->setVisible (true);
            }
            percent (500);
            for (auto& s : all)
                s.panel->setVisible (false);
            line << ", hidden " << percent (10000);
            for (auto& s : all)
                s.close();
            out.add (line);
        }
    }
   #else
    juce::ignoreUnused (files);
   #endif
    return out;
}

juce::StringArray audioBeside (const juce::StringArray& files)
{
    juce::StringArray out;
    std::vector<Script> scripts;
    for (const auto& f : files)
        scripts.push_back (load (juce::File (f), nullptr));
    struct Sound final : juce::Thread
    {
        explicit Sound (std::vector<Script>& all) : Thread ("test sound"), scripts (all) {}
        void run() override
        {
            constexpr auto period = 128.0 / 48.0; // ms
            double phase = 0;
            auto next = juce::Time::getMillisecondCounterHiRes();
            while (! threadShouldExit())
            {
                const auto start = juce::Time::getMillisecondCounterHiRes();
                for (auto& s : scripts)
                {
                    juce::AudioBuffer<float> buffer (2, 128);
                    juce::MidiBuffer midi;
                    tone (buffer, phase);
                    s.plugin->processBlock (buffer, midi);
                }
                times.push_back (juce::Time::getMillisecondCounterHiRes() - start);
                next = juce::jmax (next + period, start);
                const auto left = next - juce::Time::getMillisecondCounterHiRes();
                if (left > 0.2)
                    wait (left);
            }
        }
        std::vector<Script>& scripts;
        std::vector<double> times;
    };
    for (const auto shown : { false, true, false, true, false, true, false, true, false, true })
    {
        if (shown)
            for (auto& s : scripts)
                s.open();
        const auto from = juce::Time::getMillisecondCounter();
        Sound sound (scripts);
        sound.times.reserve (20000);
        sound.startThread (juce::Thread::Priority::highest);
        while (juce::Time::getMillisecondCounter() - from < 10000)
        {
            for (auto& s : scripts)
                if (s.display != nullptr)
                    s.display->pumpForTest();
            juce::Thread::sleep (5);
        }
        sound.stopThread (5000);
        auto& t = sound.times;
        std::sort (t.begin(), t.end());
        const auto late = std::count_if (t.begin(), t.end(), [] (double ms) { return ms > 128.0 / 48.0; });
        juce::String line = juce::String (shown ? "with displays" : "without displays") + ": " + juce::String ((int) t.size()) + " blocks of 128, median "
                            + juce::String (t[t.size() / 2], 3) + " ms, 99.9 % " + juce::String (t[t.size() * 999 / 1000], 3) + " ms, longest " + juce::String (t.back(), 3)
                            + " ms, over 2.67 ms: " + juce::String ((int) late);
        for (auto& s : scripts)
            if (s.display != nullptr)
                line += "; " + s.plugin->getName() + " " + juce::String (s.display->status().frames / 10.0, 1) + " frames a second";
        out.add (line);
        for (auto& s : scripts)
            s.close();
    }
    return out;
}
} // namespace

juce::StringArray jsfxDisplayShots (const juce::File& list, const juce::File& folder)
{
    juce::StringArray lines, out;
    lines.addLines (list.loadFileAsString());
    if (lines.size() < 2)
        return out;
    jsfx::setUserFolders ({ lines[0] });
    const auto mode = juce::SystemStats::getEnvironmentVariable ("LYNX_JSFX_SHOT_MODE", {});
    if (mode == "openings" || mode == "audio" || mode == "memory" || mode == "idle")
    {
        lines.remove (0);
        lines.removeEmptyStrings();
        return mode == "audio" ? audioBeside (lines) : mode == "memory" ? memory (lines) : mode == "idle" ? idle (lines) : openings (lines);
    }
    const auto sweep = mode == "sweep", silent = mode == "silent";
    for (int i = 1; i < lines.size(); ++i)
    {
        if (lines[i].trim().isEmpty())
            continue;
        const juce::File file (lines[i]);
        const auto name = juce::File::createLegalFileName (file.getFileNameWithoutExtension()).replaceCharacter (' ', '_');
        try
        {
            auto s = load (file, nullptr);
            for (const auto scale : { 1.0f, 1.5f, 2.0f })
            {
                if (sweep && scale != 1.0f)
                    break;
                s.open (scale);
                std::vector<double> times;
                auto phase = 0.0;
                juce::MidiBuffer midi;
                for (int b = 0; b < (sweep ? 25 : 100) && s.display != nullptr; ++b)
                {
                    juce::AudioBuffer<float> buffer (2, 256);
                    if (silent)
                        buffer.clear();
                    else
                        tone (buffer, phase);
                    s.plugin->processBlock (buffer, midi);
                    midi.clear();
                    s.display->pumpForTest();
                    juce::Thread::sleep (10);
                    if (s.display->status().frames > 1)
                        times.push_back (s.display->status().lastFrameMs);
                }
                if (s.display != nullptr)
                    s.until ([&] { return s.display->status().frames > 1; });
                save (s.panel->createComponentSnapshot (s.panel->getLocalBounds(), true, scale), folder.getChildFile (name + "-" + juce::String (juce::roundToInt (scale * 100.0f)) + ".png"));
                std::sort (times.begin(), times.end());
                const auto status = s.display != nullptr ? s.display->status() : JsfxDisplay::Status();
                out.add (file.getFileName() + "\t" + juce::String (juce::roundToInt (scale * 100.0f)) + " %\t"
                         + (s.display == nullptr ? "no display: " + jsfxPanelNote (*s.panel)
                                                 : juce::String (s.display->getWidth()) + "x" + juce::String (s.display->getHeight()) + "\tframes " + juce::String (status.frames)
                                                       + "\tnew pictures " + juce::String (status.published) + "\tmedian ms "
                                                       + juce::String (times.empty() ? 0.0 : times[times.size() / 2], 2) + (status.stopped ? "\tSTOPPED" : "") + "\t"
                                                       + jsfxPanelNote (*s.panel)));
                s.close();
            }
        }
        catch (const std::exception& e)
        {
            out.add (file.getFileName() + "\t" + juce::String::fromUTF8 (e.what()));
        }
    }
    return out;
}

juce::String jsfxDisplayLeftWaiting (const juce::File& folder, int ms)
{
    // once its file is there it draws text in new fonts for a while (LYNX's font code runs on its thread) and asks for more files
    const char* const script = R"(desc:LYNX test - left waiting
@gfx 200 100
h = file_open("a.txt"); h > 0 ? file_close(h);
gfx_setfont(1, "Arial", 11); gfx_drawstr("one"); gfx_setfont(2, "Courier New", 17, 'b'); gfx_drawstr("two");
h = file_open("b.txt"); h > 0 ? file_close(h);
i = 0; loop(1500, gfx_x = 0; gfx_y = 0; gfx_setfont(3, i & 1 ? "Times New Roman" : "Arial", 8 + i % 90, i & 2 ? 'i' : 0); gfx_drawstr("three"); i += 1);
)";
    static std::atomic<bool> waiting { false };
    auto& hook = jsfx::fileHookForTest(); // (made before the next one: gone after it)
    // ms < 0: it wakes up at the worst moment, when the process already takes its static data down
    struct AtTheEnd
    {
        ~AtTheEnd()
        {
            go.signal();
            juce::Thread::sleep (700);
        }
        juce::WaitableEvent go { true };
    };
    static AtTheEnd end;
    hook = [ms] {
        if (waiting.exchange (true)) // (the first file only)
            return;
        if (ms < 0)
            end.go.wait();
        else
            juce::Thread::sleep (ms > 0 ? ms : 3600000);
    };
    try
    {
        safewrite::replaceWithText (folder.getChildFile ("a.txt"), "1");
        safewrite::replaceWithText (folder.getChildFile ("b.txt"), "2");
        auto s = load (folder.getChildFile ("lynx_test_left.jsfx"), script);
        s.open();
        require (s.until ([&] { return waiting.load(); }), "the display does not open its file");
        s.close();
        s.plugin = nullptr;
    }
    catch (const std::exception& e)
    {
        return juce::String ("ERROR left waiting: ") + juce::String::fromUTF8 (e.what());
    }
    return JsfxDisplay::leftBehind() > 0 ? juce::String ("OK (left behind)") : juce::String ("OK (ended)");
}

juce::String jsfxDisplayTest (const juce::File& folder)
{
    const auto temp = juce::File::createTempFile ("lynx-jsfx-display");
    const juce::ScopeGuard cleanup { [&temp] { temp.deleteRecursively(); } };
    temp.createDirectory();
    folder.createDirectory();
    juce::StringArray notes;
    try
    {
        check (folder, temp, notes);
    }
    catch (const std::exception& e)
    {
        return juce::String ("ERROR display: ") + juce::String::fromUTF8 (e.what());
    }
    return "OK (" + notes.joinIntoString (", ") + ")";
}
} // namespace lynx
