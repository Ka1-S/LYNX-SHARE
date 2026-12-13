#pragma once

// Frame times per native window (round 190wd, the 0.1.35 performance audit). ui/FrameProbe.h's probe sits on the main
// window only, but on Windows the docked panels (Playlist, Channel rack, Piano roll, Mixer, Browser and the plugin windows
// are native child windows there, ui/NativeChild.h) and every detached window (Settings, the Tools guide, effect editors)
// paint and present on their own: their frames never reached it, so --uiperf's "window frames" line on Windows was the
// toolbar's and the hint bar's rate, not the Playlist's. While on, every window LYNX has on the desktop gets a probe of its
// own (the same transparent, never-drawn FrameProbe, on top of that window's content), and the report has, per window, the
// frames, the gaps between them (p50 / p95 / p99 / max) and the vertical blanks it missed while it moved (gaps up to 100 ms:
// longer ones are a pause or a hitch, counted by the hitch columns).
// On only with --uiperf (each step's "per window" lines) or LYNX_TRACE_UI (ui.log: one line per window every 5 s). Off,
// nothing is made: no timer, no probe, no listener.

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/FrameProbe.h"
#include "ui/FrameTicker.h"
#include "ui/NativeChild.h"
#include "ui/UiTrace.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <typeinfo>
#include <vector>

namespace lynx::ui::windowframes
{
// Per-window frame numbers of one span (pure: tests and --uiperf). `times`: the frames' times (ms, ascending); `periodMs`:
// the display's frame period (0: unknown, no missed count).
struct Numbers
{
    FrameStats stats;
    int missed = 0, periods = 0; // vertical blanks missed / passed, in gaps up to 100 ms

    static Numbers of (const std::vector<double>& times, double spanMs, double periodMs)
    {
        Numbers n;
        n.stats = FrameStats::of (times, spanMs);
        if (periodMs <= 0.0)
            return n;
        for (std::size_t i = 1; i < times.size(); ++i)
            if (const auto gap = times[i] - times[i - 1]; gap <= 100.0)
            {
                const auto blanks = std::max (1, (int) std::lround (gap / periodMs));
                n.periods += blanks;
                n.missed += blanks - 1;
            }
        return n;
    }

    juce::String describe() const
    {
        return juce::String (stats.frames) + " frames, " + juce::String (stats.fps, 1) + " fps, gap p50 " + juce::String (stats.p50, 1) + " / p95 "
               + juce::String (stats.p95, 1) + " / p99 " + juce::String (stats.p99, 1) + " / max " + juce::String (stats.max, 1) + " ms, > 33 ms "
               + juce::String (stats.hitches33) + ", > 50 ms " + juce::String (stats.hitches)
               + (periods > 0 ? ", missed vblanks " + juce::String (missed) + " of " + juce::String (periods) + " ("
                                    + juce::String (100.0 * (double) missed / (double) periods, 1) + " %)"
                              : juce::String());
    }
};

class Registry final : public juce::DeletedAtShutdown, private juce::Timer, private juce::ComponentListener
{
public:
    // (deleted with JUCE's other shutdown objects, while the message thread and its timers still exist)
    static Registry& get()
    {
        if (instance() == nullptr)
            instance() = new Registry();
        return *instance();
    }

    // --uiperf: probes on every window from now on (message thread)
    void start()
    {
        if (! running)
        {
            running = true;
            scan();
            startTimer (250);
        }
    }
    // LYNX_TRACE_UI: the same, plus a line per window in ui.log every 5 s
    void startTrace()
    {
        tracing = true;
        start();
        reset();
    }

    // A new span: every window's frames cleared (and new windows probed)
    void reset()
    {
        scan();
        for (auto& w : windows)
        {
            w->times.clear();
            w->pixelOnly = 0;
            w->pixels = 0.0;
            w->dirty.clear();
        }
        spanStart = juce::Time::getMillisecondCounterHiRes();
    }

    // One line per window that painted two frames or more since reset(), the busiest first
    juce::String describe (const juce::String& indent = "    ") const
    {
        const auto span = juce::Time::getMillisecondCounterHiRes() - spanStart;
        const auto period = FrameTicker::displayPeriodMs();
        std::vector<const Window*> busy;
        for (const auto& w : windows)
            if (w->times.size() >= 2)
                busy.push_back (w.get());
        std::sort (busy.begin(), busy.end(), [] (const Window* a, const Window* b) { return a->times.size() > b->times.size(); });
        // round 190yf: the top-level window the docked panels show through (the biggest window that is not docked)
        const Window* top = nullptr;
        for (const auto& w : windows)
            if (! w->docked && w->owner != nullptr && w->times.size() >= 2
                && (top == nullptr || top->owner == nullptr
                    || w->owner->getWidth() * w->owner->getHeight() > top->owner->getWidth() * top->owner->getHeight()))
                top = w.get();
        juce::String text;
        for (const auto* w : busy)
        {
            text << indent << "window \"" << w->name << "\": " << Numbers::of (w->times, span, period).describe() << ", painted "
                 << juce::String (span > 0.0 ? w->pixels / span / 1000.0 : 0.0, 2) << " Mpx/s";
            // round 190yf: a window's own frames, apart from the 1-pixel frames JUCE fix 34 / 89 presents only so that a docked
            // panel's frame shows (Windows): "main fps" counted those too, so it fell when fix 89 merged them into own frames
            if (w->pixelOnly > 0 && span > 0.0)
                text << ", own frames " << juce::String (1000.0 * (double) ((int) w->times.size() - w->pixelOnly) / span, 1) << " fps + pixel-only "
                     << juce::String (1000.0 * (double) w->pixelOnly / span, 1) << "/s";
            // round 190yf: a docked panel's frame reaches the screen with the top-level window's next present (fix 34 / 89):
            // how long after the panel's frame that came, and how many panel frames another panel frame replaced first
            if (w->docked && top != nullptr && top != w)
            {
                std::vector<double> waits;
                int replaced = 0;
                std::size_t j = 0;
                for (std::size_t i = 0; i < w->times.size(); ++i)
                {
                    const auto t = w->times[i];
                    while (j < top->times.size() && top->times[j] < t)
                        ++j;
                    if (j == top->times.size())
                        break;
                    if (i + 1 < w->times.size() && w->times[i + 1] <= top->times[j])
                        ++replaced;
                    else
                        waits.push_back (top->times[j] - t);
                }
                if (! waits.empty())
                {
                    std::sort (waits.begin(), waits.end());
                    const auto at = [&waits] (double q) { return waits[std::min (waits.size() - 1, (std::size_t) (q * (double) waits.size()))]; };
                    text << ", shown by the top window's next frame: " << juce::String ((int) waits.size()) << " after p50 "
                         << juce::String (at (0.5), 2) << " / p95 " << juce::String (at (0.95), 2) << " / max "
                         << juce::String (waits.back(), 2) << " ms, replaced before shown " << juce::String (replaced);
                }
            }
            text << "\n";
            if (! w->dirty.empty() && span > 0.0) // (round 190y4, LYNX_UIPERF_DIRTY=1: what the frames repainted)
            {
                std::vector<std::pair<Dirty, juce::String>> rows;
                for (const auto& [what, n] : w->dirty)
                    rows.push_back ({ n, what });
                std::sort (rows.begin(), rows.end(), [] (const auto& a, const auto& b) { return a.first.frames > b.first.frames; });
                text << indent << "    repainted:";
                // (round 190y7: "[k early]" = k of them in the span's first 0.5 s, a step's own start rather than its run)
                for (std::size_t i = 0; i < rows.size() && i < 10; ++i)
                    text << " " << rows[i].second << " " << juce::String (1000.0 * rows[i].first.frames / span, 1) << "/s"
                         << (rows[i].first.early > 0 ? " [" + juce::String (rows[i].first.early) + " early]" : juce::String()) << ";";
                text << "\n";
            }
        }
        return text;
    }

    int probedWindows() const noexcept { return (int) windows.size(); }

    // every frame of every probed window: the window, the time (ms) and the dirty area in the window's coordinates
    // (--uiperf: input -> paint latency of views that are windows of their own, the docked panels on Windows)
    std::function<void (juce::Component&, double, juce::Rectangle<int>)> onAnyFrame;

private:
    // (round 190y4) the frames that repainted a component; (round 190y7) of them, those in the span's first 0.5 s
    struct Dirty
    {
        int frames = 0, early = 0;
    };

    struct Window
    {
        juce::Component::SafePointer<juce::Component> owner;
        std::unique_ptr<FrameProbe> probe;
        juce::String name;
        std::vector<double> times;
        int pixelOnly = 0;   // (round 190yf) frames of at most 2 x 2 pixels: fix 34 / 89's pixel for a docked panel
        bool docked = false; // (round 190yf) a docked panel's own native window
        double pixels = 0.0;
        std::map<juce::String, Dirty> dirty; // (round 190y4) frames that repainted each component
    };

    // round 190y4: LYNX_UIPERF_DIRTY=1, per window the components each frame repainted: the deepest ones the frame's clip
    // region meets (a docked panel's own window is left to its own probe)
    static bool dirtyWanted()
    {
        static const bool on = std::getenv ("LYNX_UIPERF_DIRTY") != nullptr;
        return on;
    }

    static void attribute (juce::Graphics& g, juce::Component& top, juce::Component& c, std::map<juce::String, Dirty>& counts, int depth, bool early)
    {
        auto any = false;
        if (depth < 12)
            for (int i = 0; i < c.getNumChildComponents(); ++i)
            {
                auto* child = c.getChildComponent (i);
                // (a see-through cover that draws nothing, as the dancers' stage without a dancer: not what repainted)
                if (! child->isVisible() || dynamic_cast<FrameProbe*> (child) != nullptr || child->isOnDesktop() || nativechild::isAttached (*child)
                    || (bool) child->getProperties().getWithDefault ("lynxOverlayIgnores", false))
                    continue;
                // (round 190y7) wholly under a later opaque sibling (a panel under a maximised one): JUCE does not paint it,
                // so it is not what repainted (it read as the Channel rack repainting under the maximised Playlist)
                auto under = false;
                for (int j = i + 1; j < c.getNumChildComponents() && ! under; ++j)
                    if (const auto* s = c.getChildComponent (j); s->isVisible() && s->isOpaque() && s->getBounds().contains (child->getBounds()))
                        under = true;
                if (under)
                    continue;
                if (g.clipRegionIntersects (top.getLocalArea (child, child->getLocalBounds())))
                {
                    any = true;
                    attribute (g, top, *child, counts, depth + 1, early);
                }
            }
        if (! any && &c != &top)
        {
            auto what = className (c);
            // (a plain JUCE class: which view it belongs to)
            if (auto* parent = c.getParentComponent(); parent != nullptr && parent != &top && juce::String (typeid (c).name()).contains ("4juce"))
                what = className (*parent) + ">" + what;
            if (c.getName().isNotEmpty())
                what << " '" << c.getName().substring (0, 24) << "'";
            auto& n = counts[what];
            ++n.frames;
            n.early += early ? 1 : 0;
        }
    }

    static Registry*& instance()
    {
        static Registry* r = nullptr;
        return r;
    }

    Registry() = default;
    ~Registry() override
    {
        instance() = nullptr;
        stopTimer();
        for (auto& w : windows)
            if (w->owner != nullptr)
                w->owner->removeComponentListener (this);
    }

    // the class name, from the mangled one ("N4lynx17PlaylistComponentE" -> "PlaylistComponent")
    static juce::String className (const juce::Component& c)
    {
        juce::String raw (typeid (c).name());
        juce::String last;
        for (int i = 0; i < raw.length();)
            if (juce::CharacterFunctions::isDigit (raw[i]))
            {
                auto len = 0;
                while (i < raw.length() && juce::CharacterFunctions::isDigit (raw[i]))
                    len = len * 10 + (raw[i++] - '0');
                last = raw.substring (i, i + len);
                i += len;
            }
            else
                ++i;
        return last.isNotEmpty() ? last : raw;
    }

    static juce::String nameOf (juce::Component& c)
    {
        auto name = c.getName();
        if (name.isEmpty())
            name = c.getTitle();
        if (name.isEmpty())
        {
            name = className (c);
            // a frame (the Workspace's docked panels are all "PanelFrame"): which view it holds, its biggest child
            const juce::Component* biggest = nullptr;
            for (auto* child : c.getChildren())
                if (dynamic_cast<FrameProbe*> (child) == nullptr
                    && (biggest == nullptr || child->getWidth() * child->getHeight() > biggest->getWidth() * biggest->getHeight()))
                    biggest = child;
            if (biggest != nullptr && name.endsWith ("Frame"))
                name << " (" << (biggest->getName().isNotEmpty() ? biggest->getName() : className (*biggest)) << ")";
        }
        return (nativechild::isAttached (c) ? "docked " : "") + name;
    }

    // Menus, tooltips and the probes' own kind are left alone (a menu's window lays out its children itself)
    static bool wanted (juce::Component& c)
    {
        if (dynamic_cast<juce::TooltipWindow*> (&c) != nullptr || dynamic_cast<FrameProbe*> (&c) != nullptr)
            return false;
        const juce::String type (typeid (c).name());
        return ! type.containsIgnoreCase ("MenuWindow") && ! type.containsIgnoreCase ("PopupMenu") && ! type.containsIgnoreCase ("Overlay");
    }

    void scan()
    {
        // windows that went away: their probe was taken off by the window's own destructor
        windows.erase (std::remove_if (windows.begin(), windows.end(), [] (const std::unique_ptr<Window>& w) { return w->owner == nullptr; }), windows.end());
        auto& desktop = juce::Desktop::getInstance();
        for (int i = 0; i < desktop.getNumComponents(); ++i)
        {
            auto* c = desktop.getComponent (i);
            if (c == nullptr || ! wanted (*c)
                || std::any_of (windows.begin(), windows.end(), [c] (const std::unique_ptr<Window>& w) { return w->owner.getComponent() == c; }))
                continue;
            auto w = std::make_unique<Window>();
            w->owner = c;
            w->name = nameOf (*c);
            w->docked = nativechild::isAttached (*c);
            w->probe = std::make_unique<FrameProbe>();
            w->probe->onFrame = [this, entry = w.get()] (double now, juce::Rectangle<int> area) {
                entry->times.push_back (now);
                entry->pixelOnly += area.getWidth() <= 2 && area.getHeight() <= 2 && ! area.isEmpty() ? 1 : 0;
                entry->pixels += (double) area.getWidth() * (double) area.getHeight();
                if (onAnyFrame != nullptr && entry->owner != nullptr)
                    onAnyFrame (*entry->owner, now, area);
            };
            if (dirtyWanted())
                w->probe->onFrameGraphics = [this, entry = w.get()] (juce::Graphics& g) {
                    if (entry->owner == nullptr)
                        return;
                    const auto early = juce::Time::getMillisecondCounterHiRes() - spanStart < 500.0;
                    // (round 190y7) a frame that painted only the pixel JUCE fix 34 asks for after a docked panel's frame
                    // (cmake/LynxPatchJuce.cmake: the top-level window presents so that the panel's frame shows): what it
                    // repainted is that panel, not the component under the pixel (it read "Workspace" / "TitleLabel")
                    if (const auto clip = g.getClipBounds(); clip.getWidth() <= 2 && clip.getHeight() <= 2 && ! clip.isEmpty())
                    {
                        auto& n = entry->dirty["(a docked panel's frame: fix 34's pixel only)"];
                        ++n.frames;
                        n.early += early ? 1 : 0;
                        return;
                    }
                    attribute (g, *entry->owner, *entry->owner, entry->dirty, 0, early);
                };
            c->addChildComponent (*w->probe);
            w->probe->setBounds (c->getLocalBounds());
            w->probe->setVisible (true);
            c->addComponentListener (this);
            windows.push_back (std::move (w));
        }
    }

    void componentMovedOrResized (juce::Component& c, bool, bool wasResized) override
    {
        if (wasResized)
            for (auto& w : windows)
                if (w->owner.getComponent() == &c && w->probe != nullptr)
                    w->probe->setBounds (c.getLocalBounds());
    }

    void timerCallback() override
    {
        scan();
        if (tracing && uitrace::enabled() && juce::Time::getMillisecondCounterHiRes() - spanStart >= 5000.0)
        {
            if (const auto text = describe ("  "); text.isNotEmpty())
                uitrace::append ("windows, last 5 s:\n" + text.trimEnd());
            reset();
        }
    }

    std::vector<std::unique_ptr<Window>> windows;
    double spanStart = 0.0;
    bool running = false, tracing = false;
};
} // namespace lynx::ui::windowframes
