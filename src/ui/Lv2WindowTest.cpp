// Issue #567's check (round 192a), see Lv2WindowTest.h.
#include <map>
#include "ui/Lv2WindowTest.h"

#if JUCE_LINUX || JUCE_BSD
#include "engine/AudioEngine.h"
#include "engine/PluginHost.h"
#include "engine/PluginSandbox.h"
#include "ui/MainComponent.h"
#include "ui/MixerComponent.h"
#include "ui/NativeChild.h"
#include "ui/PluginPicker.h"
#include "ui/PluginWindow.h"
#include "ui/ToolWindow.h"
#include "ui/WindowHints.h"
#include "ui/WindowOwner.h"
#include "ui/XdndTestSourceX11.h"

namespace juce { extern std::function<Array<Displays::Display> (float)> lynxDisplaysForChecks; } // (JUCE fix 421)

namespace lynx
{
namespace
{
constexpr unsigned int viewColour = 0x13a7c4; // (lynx_test_lv2ui.c)
constexpr int viewPixels = 240 * 120;
constexpr int restless = 40; // (sizes that change between two looks at a window that should stand still)

struct Lv2WindowTest final : juce::Timer
{
    juce::String reportPath, report;
    juce::File pictures;
    std::function<void (bool)> done;
    std::unique_ptr<AudioEngine> engine;
    std::unique_ptr<juce::DocumentWindow> window;
    MainComponent* ui = nullptr;
    juce::File project;
    bool ok = true, saved = false;

    // One thing done, and what the screen shows after it
    enum class View { shown, gone };
    struct Step
    {
        juce::String name;
        std::function<void()> act;
        View view;
        std::function<bool()> also; // (what must hold too, when the view is as wanted)
        bool slow = false;          // (it waits for the disk)
        int pixels = viewPixels;
    };
    std::vector<Step> steps;
    std::size_t next = 0;
    juce::uint32 startedAt = 0;
    bool acted = false;
    int asWanted = 0; // looks in a row that found the view as wanted
    xdndtest::SizeWatch sizes;
    int changes = 0; // of any window's size, since the look before
    void enlargeView()
    {
        const auto view = sizes.find ("LYNX test LV2 view");
        if (view.window == 0)
            fail ("the view's window was not found");
        sizes.resize (view.window, 600, 300);
    }

    void line (const juce::String& text)
    {
        report << text << "\n";
        juce::File (reportPath).replaceWithText (report);
    }

    std::shared_ptr<Effect> effect() const { return engine->getEffect (1, 0); }
    juce::AudioPluginInstance* plugin() const
    {
        auto* e = dynamic_cast<PluginEffect*> (effect().get());
        return e != nullptr ? &e->getInstance() : nullptr;
    }
    bool isOpen() const { return plugin() != nullptr && PluginWindows::isOpen (*plugin()); }
    bool isDocked() const { return isOpen() && PluginWindows::isDocked (*plugin()); }
    void open() { ui->getMixerForSnapshot().openSlotEditor (1, 0); }
    void close()
    {
        if (auto* p = plugin())
            PluginWindows::close (*p);
    }
    void editRef (const std::function<void (PluginRef&)>& edit)
    {
        engine->editSong ([&edit] (Song& song) { edit (song.mixer[1].effects[0].plugin); });
    }

    static juce::Component* findIn (juce::Component& c, const std::function<bool (juce::Component&)>& wanted)
    {
        if (wanted (c))
            return &c;
        for (auto* child : c.getChildren())
            if (auto* found = findIn (*child, wanted))
                return found;
        return nullptr;
    }
    static juce::Component* find (const std::function<bool (juce::Component&)>& wanted)
    {
        auto& desktop = juce::Desktop::getInstance();
        for (int i = desktop.getNumComponents(); --i >= 0;)
            if (auto* found = findIn (*desktop.getComponent (i), wanted))
                return found;
        return nullptr;
    }
    // the window's own tab buttons, as a click presses them (also while it says "Loading <plugin>...")
    void pressTab (const juce::String& id)
    {
        auto* button = dynamic_cast<juce::Button*> (find ([&id] (juce::Component& c) { return c.getComponentID() == id; }));
        if (button != nullptr && button->onClick)
            button->onClick();
        else
            fail ("no button " + id);
    }
    void showFrame (bool on)
    {
        if (auto* frame = find ([] (juce::Component& c) { return (bool) c.getProperties()["lynxPluginWindow"]; }))
            frame->setVisible (on);
        else
            fail ("no plugin window");
    }

    void fail (const juce::String& why)
    {
        ok = false;
        line ("FAIL " + why);
    }

    int coloured (xdndtest::Screen& screen) const
    {
        screen = xdndtest::readScreen();
        return (int) std::count (screen.pixels.begin(), screen.pixels.end(), viewColour);
    }
    void keepPicture (const xdndtest::Screen& screen, const juce::String& name) const
    {
        if (pictures == juce::File() || screen.pixels.empty())
            return;
        juce::Image image (juce::Image::RGB, screen.width, screen.height, false);
        {
            juce::Image::BitmapData data (image, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < screen.height; ++y)
                for (int x = 0; x < screen.width; ++x)
                    data.setPixelColour (x, y, juce::Colour (0xff000000u | screen.pixels[(std::size_t) y * (std::size_t) screen.width + (std::size_t) x]));
        }
        pictures.createDirectory();
        juce::FileOutputStream out (pictures.getChildFile (juce::File::createLegalFileName (name.replaceCharacter (' ', '-')) + ".png"));
        if (out.openedOk())
            juce::PNGImageFormat().writeImageToStream (image, out);
    }

    void timerCallback() override
    {
        if (next >= steps.size())
            return finish();
        auto& step = steps[next];
        if (! acted)
        {
            acted = true;
            asWanted = 0;
            startedAt = juce::Time::getMillisecondCounter();
            step.act();
            return;
        }
        // (the first look comes when what the step did has reached the screen; then two in a row must agree)
        const auto ms = (int) (juce::Time::getMillisecondCounter() - startedAt);
        if (ms < 900)
            return;
        xdndtest::Screen screen;
        const auto seen = coloured (screen);
        changes = sizes.changes (true).all;
        const auto still = changes >= 0 && changes <= restless;
        const auto wanted = ! screen.pixels.empty() && (step.view == View::shown ? seen >= step.pixels * 95 / 100 : seen == 0) && (! step.also || step.also()) && still;
        asWanted = wanted ? asWanted + 1 : 0;
        if (asWanted < 2 && ms < (step.slow ? 90000 : 12000))
            return;
        const auto passed = asWanted >= 2;
        ok = ok && passed;
        line ((passed ? "ok " : "FAIL ") + step.name + ": " + juce::String (seen) + " of " + juce::String (step.pixels) + " px of the view on the screen, "
              + (step.view == View::shown ? "all wanted" : "none wanted") + (step.also ? juce::String (step.also() ? ", as it should be opened" : ", NOT as it should be opened") : juce::String())
              + (still ? juce::String() : ", NOT still: " + juce::String (changes) + " sizes changed since the last look"));
        if (! passed)
            keepPicture (screen, juce::String ((int) next + 1).paddedLeft ('0', 2) + " " + step.name);
        acted = false;
        ++next;
    }

    void finish()
    {
        stopTimer();
        line (ok ? "result=OK" : "result=FAILED");
        juce::MessageManager::callAsync ([this] {
            PluginWindows::closeAll();
            PluginWindows::setDockWorkspace (nullptr);
            setMainWindowForOwnership (nullptr);
            window = nullptr; // (the main component with it, before the engine)
            engine = nullptr;
            project.deleteFile();
            auto d = std::move (done);
            const auto passed = ok;
            delete this;
            d (passed);
        });
    }

    void add (const juce::String& name, std::function<void()> act, View view, std::function<bool()> also = {})
    {
        steps.push_back ({ name, std::move (act), view, std::move (also), false, viewPixels });
    }

    void addProjectSteps (const juce::String& how, std::function<bool()> asOpened)
    {
        add (how + ", project saved with it open", [this] {
            saved = false;
            ui->saveNowForTest (project, [this] { saved = true; });
        }, View::shown, [this] { return saved && project.existsAsFile(); });
        steps.back().slow = true;
        add (how + ", closed", [this] { close(); }, View::gone, [this] { return ! isOpen(); });
        add (how + ", opened by the project", [this] { ui->openFile (project); }, View::shown, std::move (asOpened));
    }

    void addSteps()
    {
        const auto ownWindow = [this] { return isOpen() && ! isDocked(); };
        const auto docked = [this] { return isDocked(); };
        const auto closed = [this] { return ! isOpen(); };
        const auto openLoading = [this] {
            open();
            // (the window is there at once, the editor comes after "Loading <plugin>...": the way #567 was reported)
            if (! isOpen() || plugin()->getActiveEditor() != nullptr)
                fail ("the window did not open with \"Loading <plugin>...\"");
        };
        add ("before", [] {}, View::gone, closed);
        add ("own window, after Loading", openLoading, View::shown, ownWindow);
        // (a UI that chooses its size, as many do: 0.1.35 never came to rest with one at any UI scale but 100 %)
        add ("own window, the view makes itself larger", [this] { enlargeView(); }, View::shown, ownWindow);
        steps.back().pixels = 600 * 300;
        add ("own window, options page", [this] { pressTab ("plugin.tab.options"); }, View::gone, ownWindow);
        add ("own window, back on the editor", [this] { pressTab ("plugin.tab.editor"); }, View::shown, ownWindow);
        add ("own window, pinned", [this] { PluginWindows::setPinnedOnTop (*plugin(), true); }, View::shown, [this] { return isOpen() && PluginWindows::isPinnedOnTop (*plugin()); });
        add ("own window, unpinned", [this] { PluginWindows::setPinnedOnTop (*plugin(), false); }, View::shown, [this] { return isOpen() && ! PluginWindows::isPinnedOnTop (*plugin()); });
        add ("own window, closed", [this] { close(); }, View::gone, closed);
        add ("own window, opened again", openLoading, View::shown, ownWindow);
        add ("own window, pinned and closed", [this] {
            PluginWindows::setPinnedOnTop (*plugin(), true);
            close();
        }, View::gone, closed);
        add ("own window, opened pinned", openLoading, View::shown, [this] { return isOpen() && PluginWindows::isPinnedOnTop (*plugin()); });
        addProjectSteps ("own window", ownWindow);
        add ("own window, unpinned and closed again", [this] {
            PluginWindows::setPinnedOnTop (*plugin(), false);
            close();
        }, View::gone, closed);
        add ("own window, options page while loading", [this, openLoading] {
            openLoading();
            pressTab ("plugin.tab.options");
        }, View::gone, [this] { return isOpen() && plugin()->getActiveEditor() != nullptr; });
        add ("own window, the editor after that", [this] { pressTab ("plugin.tab.editor"); }, View::shown, ownWindow);
        add ("own window, closed before docking", [this] { close(); }, View::gone, closed);

        if (nativechild::dockingEnabled())
        {
            add ("docked", [this] {
                editRef ([] (PluginRef& r) { r.detached = false; });
                open();
            }, View::shown, docked);
            add ("docked, options page", [this] { pressTab ("plugin.tab.options"); }, View::gone, docked);
            add ("docked, back on the editor", [this] { pressTab ("plugin.tab.editor"); }, View::shown, docked);
            add ("docked, hidden", [this] { showFrame (false); }, View::gone, docked);
            add ("docked, shown again", [this] { showFrame (true); }, View::shown, docked);
            add ("docked, detached", [this] { PluginWindows::setDetached (*plugin(), true); }, View::shown, ownWindow);
            add ("docked back", [this] { PluginWindows::setDetached (*plugin(), false); }, View::shown, docked);
            addProjectSteps ("docked", docked);
            add ("docked, closed again", [this] { close(); }, View::gone, closed);
        }

        const auto apart = [this] { return isOpen() && isSandboxedPlugin (*plugin()); };
        add ("separate process", [this] {
            editRef ([] (PluginRef& r) { r.separateProcess = true; });
            open();
        }, View::shown, apart);
        add ("separate process, the view makes itself larger", [this] { enlargeView(); }, View::shown, apart);
        steps.back().pixels = 600 * 300;
        add ("separate process, closed", [this] { close(); }, View::gone, closed);
        add ("separate process, opened again", [this] { open(); }, View::shown, apart);
        addProjectSteps ("separate process", apart);
        add ("separate process, closed again", [this] { close(); }, View::gone, closed);
    }

    void start (const juce::String& pluginPath, juce::LookAndFeel* lookAndFeel)
    {
        engine = std::make_unique<AudioEngine> (false);
        if (lookAndFeel != nullptr)
            juce::LookAndFeel::setDefaultLookAndFeel (lookAndFeel);
        window = std::make_unique<juce::DocumentWindow> ("LYNX lv2 window test", juce::Colours::darkgrey, 0);
        ui = new MainComponent (*engine, false);
        ui->keepLayoutInSavesForSnapshot(); // (the open windows go into the project, as in the real window)
        window->setUsingNativeTitleBar (true);
        window->setContentOwned (ui, false);
        window->setBounds (20, 20, 1240, 760);
        window->setVisible (true);
        setMainWindowForOwnership (window.get());
        project = juce::File::createTempFile (".lynx");
        line ("docking=" + juce::String ((int) nativechild::dockingEnabled()));
        line ("scale=" + juce::String (juce::roundToInt (100.0f * juce::Desktop::getInstance().getGlobalScaleFactor())));

        auto& host = engine->getPluginHost();
        host.addPluginFile (juce::File (pluginPath));
        PluginRef ref;
        for (const auto& type : host.getKnownPlugins().getTypes())
            if (type.pluginFormatName == "LV2" && type.fileOrIdentifier == "urn:lynx:test-lv2ui")
            {
                ref.id = type.createIdentifierString().toStdString();
                ref.name = type.name.toStdString();
            }
        if (ref.id.empty())
        {
            fail ("the test plugin was not found in " + pluginPath);
            return finish();
        }
        ref.detached = true;
        engine->editSong ([&ref] (Song& song) {
            while (song.mixer.size() < 2)
                song.mixer.emplace_back();
            EffectSlot slot;
            slot.kind = EffectKind::plugin;
            slot.plugin = ref;
            song.mixer[1].effects.push_back (slot);
        });
        addSteps();
        startTimer (300);
    }
};

// --viewsizetest: see Lv2WindowTest.h
struct ViewSizeTest final : juce::Timer
{
    static constexpr const char* viewName = "LYNX test view";
    static constexpr int handful = 8;     // sizes of one window after a step
    static constexpr int settleMs = 3500; // a step's time to come to rest
    static constexpr int stillMs = 1000;  // and then nothing may change
    // (tools/testplugin/lynx_test_view.h: "fixed", "limited", "restless" or none)
    const juce::String kind = juce::SystemStats::getEnvironmentVariable ("LYNX_TEST_VIEW_KIND", {});
    int closing() const { return ownLimits() ? 4 : 3; } // the last phase
    bool ownLimits() const { return kind == "limited" || kind == "restless"; }
    // a view the user may not resize in LYNX's own window. (LYNX gives every CLAP and VST2 view one size)
    bool oneSize() const { return ! cases[next].ref.separateProcess && (kind == "fixed" || cases[next].name.startsWith ("CLAP") || cases[next].name == "VST"); }

    juce::String reportPath, report;
    std::function<void (bool)> done;
    std::unique_ptr<AudioEngine> engine;
    std::unique_ptr<juce::DocumentWindow> window;
    MainComponent* ui = nullptr;
    struct Case
    {
        juce::String name;
        PluginRef ref;
    };
    std::vector<Case> cases;
    std::size_t next = 0;
    int phase = 0;
    juce::uint32 since = 0;
    bool ok = true, settling = false;
    int pulls = 0;
    xdndtest::SizeWatch::View pulled;
    std::map<bool, std::pair<int, int>> firstSize; // (by "separate process") the first format's window as it opened: the view is the same in all
    juce::Point<int> place; // (before its edge is pulled)
    int rim = 0; // the window's title bar and frame: what its height is more than the view's when it opens
    xdndtest::SizeWatch sizes;
    xdndtest::SizeWatch::Changes before, after; // (until a step should be at rest, and in the second after that)

    void line (const juce::String& text)
    {
        report << text << "\n";
        juce::File (reportPath).replaceWithText (report);
    }
    void act()
    {
        const auto view = sizes.find (viewName);
        std::ignore = sizes.changes (true);
        if (phase == 0)
        {
            // (an insert of its own: a slot keeps its window's size for the next plugin put there)
            engine->editSong ([this] (Song& song) {
                while (song.mixer.size() < next + 2)
                    song.mixer.emplace_back();
                EffectSlot slot;
                slot.kind = EffectKind::plugin;
                slot.plugin = cases[next].ref;
                song.mixer[next + 1].effects = { slot };
            });
            ui->getMixerForSnapshot().openSlotEditor ((int) next + 1, 0);
        }
        else if (phase == 1) // the plugin's own handle
            sizes.rename (view.window, std::string (viewName) + " 600x300");
        else if (phase == 2) // the window's edge
        {
            pulled = view;
            pulls = 1;
            sizes.resize (view.holder, view.holderWidth + 150, view.holderHeight + 90);
        }
        else if (phase < closing()) // the edge again, to less than the view's least size
            sizes.resize (view.holder, 100, 80);
        else
            engine->editSong ([this] (Song& song) { song.mixer[next + 1].effects.clear(); });
        settling = true;
        since = juce::Time::getMillisecondCounter();
    }
    void timerCallback() override
    {
        if (next >= cases.size())
            return finish();
        if (since == 0)
            return act();
        const auto ms = (int) (juce::Time::getMillisecondCounter() - since);
        const auto over = settling && ms >= settleMs;
        // (the window manager leaves such a request undone now and then: asked again)
        if (settling && phase == 2 && ms > 400 * pulls && pulls < 4 && sizes.find (viewName).holderWidth == pulled.holderWidth)
        {
            ++pulls;
            sizes.resize (pulled.holder, pulled.holderWidth + 150, pulled.holderHeight + 90);
        }
        after = sizes.changes (over);
        if (over)
        {
            before = after;
            settling = false;
            since = juce::Time::getMillisecondCounter();
            return;
        }
        if (settling || ms < stillMs)
            return;
        if (phase < closing())
            look();
        phase = phase == closing() ? 0 : phase + 1;
        next += phase == 0 ? 1 : 0;
        since = 0;
    }
    // what LYNX's window for the plugin tells the window manager about its sizes: as wanted now (empty), else what it says.
    // (Asked as soon as it is open: any later move or resize puts it right, and a user has done neither yet)
    juce::String wrongLimits() const
    {
        for (int i = 0; i < juce::TopLevelWindow::getNumTopLevelWindows(); ++i)
            if (auto* w = juce::TopLevelWindow::getTopLevelWindow (i); w != nullptr && w != window.get() && w->isVisible() && w->getName().contains (cases[next].ref.name))
            {
                const auto seen = windowhints::seenForTest (*w);
                if (! cases[next].ref.separateProcess && seen.fixedSize != oneSize())
                    return (oneSize() ? "it should have one size: " : "it should be resizable: ") + seen.detail;
                return seen.sizeHintsMatch ? juce::String() : seen.detail;
            }
        return "no window of LYNX's for it";
    }
    void look()
    {
        const char* const did[] = { "opened", "the plugin asked for 600x300", "the window pulled by 150x90", "the window pulled to 100x80" };
        const auto view = sizes.find (viewName);
        const auto screen = xdndtest::readScreen();
        const auto shown = (int) std::count (screen.pixels.begin(), screen.pixels.end(), viewColour);
        const auto still = before.most <= handful && after.all == 0;
        const auto whole = view.window != 0 && shown >= view.width * view.height * 95 / 100;
        if (phase == 0)
            rim = view.holderHeight - view.height;
        // (a pixel either way: LYNX's sizes are whole numbers at 100 %). Asked of an LV2 view that was pulled: a view that chose
        // its own size may be narrower than LYNX's narrowest window, and a CLAP or VST2 one may keep its size
        const auto fills = std::abs (view.holderWidth - view.width) <= 2 && rim >= 0 && rim < 120 && std::abs (view.holderHeight - view.height - rim) <= 2;
        // (an LV2 window opened 1.5 or 2 times too large at 150 and 200 %, whole and at rest)
        const auto first = phase != 0 ? std::pair (view.holderWidth, view.holderHeight)
                                      : firstSize.try_emplace (cases[next].ref.separateProcess, view.holderWidth, view.holderHeight).first->second;
        const auto sameSize = std::abs (view.holderWidth - first.first) <= 4 && std::abs (view.holderHeight - first.second) <= 4;
        const auto limits = wrongLimits();
        const auto kept = phase != 2 || ! oneSize() || (view.holderWidth == pulled.holderWidth && view.holderHeight == pulled.holderHeight);
        // (a view with limits of its own keeps them, and the window follows it: its height, the width may be LYNX's narrowest)
        const auto obeyed = kind != "limited" || (view.width >= 240 && std::abs (view.width - 2 * view.height) <= 3 && std::abs (view.holderHeight - view.height - rim) <= 2);
        // (the window of a view with limits of its own is whole again after each pull, and has not moved)
        const auto follows = kind != "restless" || std::abs (view.holderHeight - view.height - rim) <= 2;
        if (phase == 1)
            place = { view.holderX, view.holderY };
        const auto stays = ! ownLimits() || phase < 2 || (std::abs (view.holderX - place.x) <= 1 && std::abs (view.holderY - place.y) <= 1);
        const auto good = still && whole && sameSize && limits.isEmpty() && kept && obeyed && follows && stays && (fills || phase != 2 || kind.isNotEmpty() || ! cases[next].name.startsWith ("LV2"));
        ok = ok && good;
        line (juce::String (good ? "ok   " : "FAIL ") + cases[next].name + ", " + did[phase] + ": view " + juce::String (view.width) + "x" + juce::String (view.height) + " in a window of "
              + juce::String (view.holderWidth) + "x" + juce::String (view.holderHeight) + (fills ? ", which it fills, " : ", which it does NOT fill, ") + juce::String (shown) + " px of it on the screen; " + (sameSize ? juce::String() : "the first format's window opened " + juce::String (first.first) + "x" + juce::String (first.second) + "; ") + juce::String (before.all)
              + " sizes changed (at most " + juce::String (before.most) + " of one window), " + juce::String (after.all) + " in the second after that"
              + (kept ? "" : "; a window of one size was PULLED") + (obeyed && follows ? "" : "; the view's own limits are NOT kept") + (stays ? "" : "; the window MOVED to " + juce::String (view.holderX) + "," + juce::String (view.holderY) + " from " + place.toString())
              + (limits.isEmpty() ? juce::String() : "; the window manager may not resize it as it should: " + limits));
    }
    void finish()
    {
        stopTimer();
        line (ok && ! cases.empty() ? "result=OK" : "result=FAILED");
        juce::MessageManager::callAsync ([this] {
            PluginWindows::closeAll();
            PluginWindows::setDockWorkspace (nullptr);
            setMainWindowForOwnership (nullptr);
            window = nullptr;
            engine = nullptr;
            auto d = std::move (done);
            const auto passed = ok && ! cases.empty();
            delete this;
            d (passed);
        });
    }
    void start (const juce::StringArray& plugins, juce::LookAndFeel* lookAndFeel)
    {
        engine = std::make_unique<AudioEngine> (false);
        if (lookAndFeel != nullptr)
            juce::LookAndFeel::setDefaultLookAndFeel (lookAndFeel);
        window = std::make_unique<juce::DocumentWindow> ("LYNX view size test", juce::Colours::darkgrey, 0);
        ui = new MainComponent (*engine, false);
        window->setUsingNativeTitleBar (true);
        window->setContentOwned (ui, false);
        window->setBounds (20, 20, 900, 560);
        window->setVisible (true);
        setMainWindowForOwnership (window.get());
        line ("scale=" + juce::String (juce::roundToInt (100.0f * juce::Desktop::getInstance().getGlobalScaleFactor())));
        auto& host = engine->getPluginHost();
        for (const auto& path : plugins)
        {
            host.addPluginFile (juce::File (path));
            auto found = false;
            for (const auto& type : host.getKnownPlugins().getTypes())
                if (type.pluginFormatName == "LV2" ? path.endsWith (".lv2") : juce::File (path) == juce::File (type.fileOrIdentifier))
                    for (const auto apart : { false, true })
                    {
                        Case c;
                        c.name = type.pluginFormatName + (apart ? ", separate process" : "");
                        c.ref.id = type.createIdentifierString().toStdString();
                        c.ref.name = type.name.toStdString();
                        c.ref.detached = true;
                        c.ref.separateProcess = apart;
                        cases.push_back (c);
                        found = true;
                    }
            if (! found)
            {
                ok = false;
                line ("FAIL no plugin in " + path);
            }
        }
        startTimer (20);
    }
};

// --viewsizetest with LYNX_TEST_VIEW_KIND=windows: LYNX's own resizable windows (the Mixer and the Piano roll detached, a tool
// window) keep their least size, and the Plugin picker its one size: opened, pulled larger, and pulled far below that, with a
// window manager; then again after a rest, after they were hidden and shown, and on a screen of another scale (round 192a)
struct OwnWindowsTest final : juce::Timer
{
    juce::String reportPath, report;
    std::function<void (bool)> done;
    std::unique_ptr<AudioEngine> engine;
    std::unique_ptr<juce::DocumentWindow> window;
    MainComponent* ui = nullptr;
    std::vector<std::pair<juce::String, juce::Component::SafePointer<juce::ResizableWindow>>> windows;
    std::map<juce::String, juce::Rectangle<int>> first; // (as they opened)
    xdndtest::SizeWatch sizes;
    int phase = 0;
    bool ok = true;

    void line (const juce::String& text)
    {
        report << text << "\n";
        juce::File (reportPath).replaceWithText (report);
    }
    void pull (bool larger)
    {
        for (auto& [name, w] : windows)
            if (auto* peer = w != nullptr ? w->getPeer() : nullptr)
            {
                const auto now = juce::Desktop::getInstance().getDisplays().logicalToPhysical (peer->getBounds());
                sizes.resize ((unsigned long) (juce::pointer_sized_uint) peer->getNativeHandle(), larger ? now.getWidth() + 60 : 60, larger ? now.getHeight() + 40 : 40);
            }
    }
    void look (const juce::String& did, bool least)
    {
        for (auto& [name, w] : windows)
        {
            auto* peer = w != nullptr ? w->getPeer() : nullptr;
            const auto oneSize = w != nullptr && ! w->isResizable();
            static juce::ComponentBoundsConstrainer none;
            auto* c = w == nullptr ? nullptr : oneSize ? &none : w->getConstrainer();
            if (peer == nullptr || c == nullptr)
            {
                ok = false;
                line ("FAIL " + name + ", " + did + ": no window with limits");
                continue;
            }
            const auto now = juce::Desktop::getInstance().getDisplays().logicalToPhysical (peer->getBounds());
            const auto factor = peer->getPlatformScaleFactor();
            const auto frame = peer->getFrameSize();
            auto& opened = first.try_emplace (name, now).first->second;
            const auto minW = oneSize ? opened.getWidth() : (int) (factor * c->getMinimumWidth()) - frame.getLeftAndRight(), minH = oneSize ? opened.getHeight() : (int) (factor * c->getMinimumHeight()) - frame.getTopAndBottom();
            const auto seen = windowhints::seenForTest (*w);
            const auto size = least || oneSize ? std::abs (now.getWidth() - minW) <= 2 && std::abs (now.getHeight() - minH) <= 2 : now.getWidth() >= minW && now.getHeight() >= minH;
            const auto good = size && minW > 60 && minH > 40 && seen.sizeHintsMatch && seen.fixedSize == oneSize;
            ok = ok && good;
            line ((good ? "ok   " : "FAIL ") + name + ", " + did + ": " + juce::String (now.getWidth()) + "x" + juce::String (now.getHeight()) + " at " + now.getPosition().toString() + (oneSize ? ", its one size " : ", its least size ")
                  + juce::String (minW) + "x" + juce::String (minH) + "; " + seen.detail);
        }
    }
    void timerCallback() override
    {
        if (phase == 0)
        {
            for (const auto panel : { workspace::Panel::mixer, workspace::Panel::pianoRoll })
            {
                ui->showPanelForCheck (panel);
                ui->workspaceForTest().setDetached (panel, true);
            }
            showPluginPicker (*engine, true, [] (PluginRef) {});
            auto content = std::make_unique<juce::Component>();
            content->setSize (720, 480);
            openToolWindow (std::move (content), "LYNX tool window", "round192atool", true);
            for (int i = 0; i < juce::TopLevelWindow::getNumTopLevelWindows(); ++i)
                if (auto* w = dynamic_cast<juce::ResizableWindow*> (juce::TopLevelWindow::getTopLevelWindow (i)); w != nullptr && w != window.get() && w->isVisible())
                    windows.emplace_back (w->getName(), w);
            if (windows.size() != 4)
            {
                ok = false;
                line ("FAIL four windows wanted, " + juce::String ((int) windows.size()) + " opened");
            }
        }
        else if (phase == 1)
        {
            look ("opened", false);
            pull (true);
        }
        else if (phase == 2)
        {
            look ("pulled larger", false);
            pull (false);
        }
        else if (phase == 3)
        {
            look ("pulled to 60x40", true);
        }
        else if (phase == 4 || phase == 7 || phase == 10) // (nothing painted for 5 s: a window gives its picture back after 3)
            each ([] (juce::ResizableWindow& w) { w.repaint(); });
        else if (phase == 5)
        {
            look ("at rest, then painted again", true);
            each ([] (juce::ResizableWindow& w) { w.setVisible (false); });
        }
        else if (phase == 6)
            each ([] (juce::ResizableWindow& w) { w.setVisible (true); });
        else if (phase == 8)
        {
            look ("hidden and shown again, at rest, painted again", true);
            // the screen's right half as a second one, of 150 %
            juce::lynxDisplaysForChecks = [] (float master) {
                juce::Array<juce::Displays::Display> list;
                for (const auto second : { false, true })
                {
                    juce::Displays::Display d;
                    d.totalArea = d.userArea = { second ? 800 : 0, 0, 800, 1000 };
                    d.scale = master * (second ? 1.5 : 1.0);
                    d.isMain = ! second;
                    d.dpi = 96.0 * d.scale;
                    list.add (d);
                }
                return list;
            };
            refreshScreens();
        }
        else if (phase == 9)
        {
            const auto& displays = juce::Desktop::getInstance().getDisplays().displays;
            const auto place = displays.getLast().userArea.getPosition() + juce::Point<int> (30, 60);
            each ([place] (juce::ResizableWindow& w) { w.setTopLeftPosition (place); });
            first.clear(); // (as many points, more pixels)
        }
        else if (phase == 11)
        {
            each ([this] (juce::ResizableWindow& w) {
                if (auto* peer = w.getPeer(); peer == nullptr || std::abs (peer->getPlatformScaleFactor() - 1.5) > 0.01)
                {
                    ok = false;
                    line ("FAIL " + w.getName() + ": it did not come to the screen of 150 %");
                }
            });
            look ("moved to a screen of 150 %, at rest, painted again", false);
            pull (false);
        }
        else if (phase == 12)
        {
            look ("pulled to 60x40 there", true);
            juce::lynxDisplaysForChecks = nullptr;
            refreshScreens();
            return finish();
        }
        ++phase;
        startTimer (phase == 4 || phase == 7 || phase == 10 ? 5000 : 3000);
    }
    void each (const std::function<void (juce::ResizableWindow&)>& act)
    {
        for (auto& [name, w] : windows)
            if (w != nullptr)
                act (*w);
    }
    static void refreshScreens() { const_cast<juce::Displays&> (juce::Desktop::getInstance().getDisplays()).refresh(); }
    void finish()
    {
        stopTimer();
        line (ok ? "result=OK" : "result=FAILED");
        juce::MessageManager::callAsync ([this] {
            for (auto& [name, w] : windows)
                if (auto* tool = dynamic_cast<juce::DocumentWindow*> (w.getComponent()))
                    tool->closeButtonPressed();
            juce::Timer::callAfterDelay (500, [this] {
                setMainWindowForOwnership (nullptr);
                window = nullptr;
                engine = nullptr;
                auto d = std::move (done);
                const auto passed = ok;
                delete this;
                d (passed);
            });
        });
    }
    void start (juce::LookAndFeel* lookAndFeel)
    {
        engine = std::make_unique<AudioEngine> (false);
        if (lookAndFeel != nullptr)
            juce::LookAndFeel::setDefaultLookAndFeel (lookAndFeel);
        window = std::make_unique<juce::DocumentWindow> ("LYNX own windows test", juce::Colours::darkgrey, 0);
        ui = new MainComponent (*engine, false);
        window->setUsingNativeTitleBar (true);
        window->setContentOwned (ui, false);
        window->setBounds (20, 20, 900, 560);
        window->setVisible (true);
        setMainWindowForOwnership (window.get());
        line ("scale=" + juce::String (juce::roundToInt (100.0f * juce::Desktop::getInstance().getGlobalScaleFactor())));
        startTimer (1500);
    }
};
} // namespace

void runLv2WindowTest (const juce::String& pluginPath, const juce::String& reportPath, const juce::File& pictures, juce::LookAndFeel* lookAndFeel,
                       std::function<void (bool)> done)
{
    auto* test = new Lv2WindowTest();
    test->reportPath = reportPath;
    test->pictures = pictures;
    test->done = std::move (done);
    test->start (pluginPath, lookAndFeel);
}

void runViewSizeTest (const juce::StringArray& plugins, const juce::String& reportPath, juce::LookAndFeel* lookAndFeel, std::function<void (bool)> done)
{
    if (juce::SystemStats::getEnvironmentVariable ("LYNX_TEST_VIEW_KIND", {}) == "windows")
    {
        auto* own = new OwnWindowsTest();
        own->reportPath = reportPath;
        own->done = std::move (done);
        own->start (lookAndFeel);
        return;
    }
    auto* test = new ViewSizeTest();
    test->reportPath = reportPath;
    test->done = std::move (done);
    test->start (plugins, lookAndFeel);
}
} // namespace lynx
#else
namespace lynx
{
void runLv2WindowTest (const juce::String&, const juce::String& reportPath, const juce::File&, juce::LookAndFeel*, std::function<void (bool)> done)
{
    juce::File (reportPath).replaceWithText ("result=OK (nothing to check: LYNX hosts LV2 on Linux only)\n");
    done (true);
}
void runViewSizeTest (const juce::StringArray&, const juce::String& reportPath, juce::LookAndFeel*, std::function<void (bool)> done)
{
    juce::File (reportPath).replaceWithText ("result=OK (Linux only)\n");
    done (true);
}
} // namespace lynx
#endif
