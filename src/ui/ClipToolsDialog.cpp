#include "ui/ClipToolsDialog.h"

#include "core/ClipEnvelope.h"
#include "core/ClipOps.h"
#include "core/ClipTools.h"
#include "core/UndoNames.h"
#include "engine/AudioEngine.h"
#include "engine/SafeText.h"
#include "ui/DialogFrame.h"
#include "ui/HintBar.h"
#include "ui/I18n.h"
#include "ui/Theme.h"
#include "ui/WindowOwner.h"

#include <atomic>
#include <cmath>

namespace lynx::ui::cliptoolsdlg
{
namespace
{
// What the tool works on: the part of the file the clip plays, and how its ticks meet those frames
struct Source
{
    std::shared_ptr<const SampleData> sample;
    std::int64_t first = 0, frames = 0; // file frames analysed (in file order)
    double rate = 44100.0;
    bool backwards = false;
    double perTick = 1.0;               // file frames per clip tick
    std::int64_t offset = 0, length = 0; // the clip's content ticks
    float gain = 1.0f;                  // the clip volume (linear)
    std::vector<AutomationPoint> lane;  // its volume envelope now (empty: none)
    std::uint64_t uid = 0;
    int index = -1;
    juce::String name;

    double seconds() const noexcept { return (double) frames / rate; }
    // clip tick of a time in the analysed audio (play order)
    double tickAt (double s) const noexcept { return (double) offset + s * rate / perTick; }
    double secondsAt (double tick) const noexcept { return (tick - (double) offset) * perTick / rate; }
    float laneDbAt (double s) const noexcept
    {
        return lane.empty() ? 0.0f : cliptools::dbOfValue (automationCurveAt (lane, tickAt (s)));
    }
};

bool sourceOf (AudioEngine& engine, int index, Source& out)
{
    const auto& song = engine.getSong();
    if (index < 0 || index >= (int) song.playlist.size())
        return false;
    const auto& c = song.playlist[(std::size_t) index];
    if (c.kind != ClipKind::audio || c.channel < 0 || c.channel >= (int) song.channels.size() || c.length < 1)
        return false;
    const auto& channel = song.channels[(std::size_t) c.channel];
    if (channel.sampler.warp.size() >= 2)
        return false;
    auto sample = engine.getSampleLibrary().load (lynx::utf8text::toJuce (channel.samplePath));
    if (sample == nullptr || sample->frames() == 0 || ! (sample->sampleRate > 0.0))
        return false;
    // the frames the clip plays (as Split at silence and Normalize find them: trim, stretch, pitch, direction)
    const auto span = clipops::clipSpan (channel, sample);
    const auto total = (double) span.frames;
    const auto perTick = clipops::framesPerTick (channel, c, total, sample->sampleRate, song.bpm);
    if (! (perTick > 0.0) || total <= 0.0)
        return false;
    out.backwards = clipops::playsBackwards (channel, c);
    auto from = juce::jlimit (0.0, total, (double) c.offset * perTick);
    auto to = juce::jlimit (from, total, (double) (c.offset + c.length) * perTick);
    if (out.backwards)
    {
        const auto f = total - to, t = total - from;
        from = f;
        to = t;
    }
    out.first = span.first + (std::int64_t) std::floor (from);
    out.frames = std::min<std::int64_t> ((std::int64_t) sample->frames() - out.first, (std::int64_t) std::ceil (to) - (std::int64_t) std::floor (from));
    if (out.frames <= 0)
        return false;
    out.sample = std::move (sample);
    out.rate = out.sample->sampleRate;
    out.perTick = perTick;
    out.offset = c.offset;
    out.length = c.length;
    out.gain = c.gain;
    out.lane.clear();
    if (const auto* e = clipenv::of (song, c); e != nullptr && ! clipenv::flat (e->volume, clipenv::volumeNeutral))
        out.lane = e->volume;
    out.uid = c.uid;
    out.index = index;
    out.name = lynx::utf8text::toJuce (channel.name);
    return true;
}

// What the worker measured
struct Measured
{
    cliptools::SibilanceFeatures sibilance;
    cliptools::LevelFeatures level;
    std::vector<float> peaks; // the waveform overview in play order: the peak of each column, 0..1+
    bool cancelled = false;
};

constexpr int overviewColumns = 1200;

std::shared_ptr<Measured> measure (const Source& src, Tool tool, const std::function<bool (double)>& progress)
{
    auto m = std::make_shared<Measured>();
    const auto* left = src.sample->leftData() + src.first;
    const auto* right = src.sample->isStereo() ? src.sample->rightData() + src.first : nullptr;
    const cliptools::AudioView view { left, right, src.frames, src.rate };
    if (tool == Tool::sibilance)
    {
        m->sibilance = cliptools::analyseSibilance (view, progress);
        m->cancelled = m->sibilance.cancelled;
        if (src.backwards)
            cliptools::reverse (m->sibilance);
    }
    else
    {
        m->level = cliptools::analyseLevel (view, progress);
        m->cancelled = m->level.cancelled;
        if (src.backwards)
            cliptools::reverse (m->level);
    }
    if (m->cancelled)
        return m;
    m->peaks.assign (overviewColumns, 0.0f);
    for (int col = 0; col < overviewColumns; ++col)
    {
        const auto a = src.frames * col / overviewColumns, b = std::max (a + 1, src.frames * (col + 1) / overviewColumns);
        float peak = 0.0f;
        for (auto i = a; i < b && i < src.frames; ++i)
        {
            peak = std::max (peak, std::abs (left[i]));
            if (right != nullptr)
                peak = std::max (peak, std::abs (right[i]));
        }
        m->peaks[(std::size_t) (src.backwards ? overviewColumns - 1 - col : col)] = peak;
    }
    return m;
}

class Worker final : public juce::Thread
{
public:
    Worker (Source s, Tool t) : juce::Thread ("LYNX clip tool analysis"), src (std::move (s)), tool (t) {}
    ~Worker() override { stopThread (4000); }

    void run() override
    {
        auto m = measure (src, tool, [this] (double p) {
            progress.store (p);
            return ! threadShouldExit();
        });
        if (! threadShouldExit() && ! m->cancelled)
        {
            const juce::ScopedLock lock (resultLock);
            result = std::move (m);
        }
        progress.store (1.0);
        finished.store (true);
    }

    std::shared_ptr<Measured> take()
    {
        const juce::ScopedLock lock (resultLock);
        return std::move (result);
    }

    Source src;
    Tool tool;
    std::atomic<double> progress { 0.0 };
    std::atomic<bool> finished { false };

private:
    juce::CriticalSection resultLock;
    std::shared_ptr<Measured> result;
};

juce::TextLayout layoutOf (const juce::String& text, const juce::Font& font, juce::Colour colour, float width)
{
    juce::AttributedString s;
    s.append (text, font, colour);
    s.setWordWrap (juce::AttributedString::byWord);
    s.setLineSpacing (1.0f);
    juce::TextLayout layout;
    layout.createLayout (s, std::max (10.0f, width));
    return layout;
}

int heightOf (const juce::String& text, const juce::Font& font, float width)
{
    return text.isEmpty() ? 0 : (int) std::ceil (layoutOf (text, font, juce::Colours::white, width).getHeight());
}

class Panel;

// The clip as it is (faint) and as the tool leaves it, the volume curve over it, the esses marked on top
class Preview final : public juce::Component
{
public:
    explicit Preview (Panel& p) : panel (p) { setOpaque (true); }
    void paint (juce::Graphics& g) override;

private:
    Panel& panel;
};

class Panel final : public juce::Component, private juce::Timer
{
public:
    Panel (Source s, Tool t, std::function<void()> whenApplied) : src (std::move (s)), tool (t), applied (std::move (whenApplied)), preview (*this), bar (progressValue)
    {
        setOpaque (true);
        if (tool == Tool::sibilance)
        {
            addControl ("sensitivity", tr ("Sensitivity"), tr ("Higher finds more. If it turns down sounds that are not esses, lower it."), 0.0, 100.0, 1.0, 50.0, {});
            addControl ("depth", tr ("Depth"), tr ("How far a strong ess is turned down. A borderline one gets half."), 1.0, 24.0, 0.5, 6.0, " dB");
            addControl ("attack", tr ("Attack"), tr ("How early each dip starts before the ess."), 0.0, 50.0, 1.0, 5.0, " ms");
            addControl ("release", tr ("Release"), tr ("How fast the volume comes back after it. Too short can sound choppy."), 5.0, 200.0, 1.0, 40.0, " ms");
        }
        else
        {
            addControl ("target", tr ("Target"), tr ("The loudness to ride towards. It starts at the clip's own average."), -40.0, -6.0, 0.5, -18.0, " LUFS");
            addControl ("range", tr ("Range"), tr ("The most the volume moves up or down."), 1.0, 18.0, 0.5, 6.0, " dB");
            addControl ("smoothing", tr ("Smoothing"), tr ("How slowly the volume moves. If it pumps, make it slower."), 50.0, 2000.0, 10.0, 400.0, " ms");
        }
        addAndMakeVisible (preview);
        addChildComponent (bar);
        bar.setPercentageDisplay (true);
        bar.setColour (juce::ProgressBar::foregroundColourId, theme::colour::accent);
        bar.setColour (juce::ProgressBar::backgroundColourId, theme::colour::bg4);
        apply.setButtonText (tr ("Apply"));
        cancel.setButtonText (tr ("Cancel"));
        dialog::styleButton (apply, true);
        dialog::styleButton (cancel, false);
        apply.addShortcut (juce::KeyPress (juce::KeyPress::returnKey));
        cancel.addShortcut (juce::KeyPress (juce::KeyPress::escapeKey));
        apply.onClick = [this] {
            if (applyNow())
                close();
        };
        cancel.onClick = [this] {
            cancelNow();
            close();
        };
        addAndMakeVisible (apply);
        addAndMakeVisible (cancel);
        apply.setEnabled (false);
        intro = tool == Tool::sibilance
                    ? tr ("Finds the S, SH and T sounds of the clip and turns its volume down there, before the mixer's effects. A de-esser after it then has less to do.")
                    : tr ("Rides the clip's volume towards a steady loudness, before the mixer's effects. A compressor after it then has less to do.");
        if (! src.lane.empty())
            intro << " " << tr ("It adds to the volume envelope the clip has.");
        // round 190y1 (#315): this clip only; a whole mixer track's pre-FX ride is the mixer track menu's item
        intro << " " << tr ("For a whole mixer track, use \"Create pre-FX volume automation\" in its menu.");
        setSize (width, 10);
        setSize (width, layoutHeight());
    }

    ~Panel() override
    {
        stopTimer();
        worker.reset();
    }

    // starts the worker (or measures here when `now`)
    void start (bool now)
    {
        if (now)
        {
            take (measure (src, tool, {}));
            return;
        }
        worker = std::make_unique<Worker> (src, tool);
        worker->startThread (juce::Thread::Priority::low);
        bar.setVisible (true);
        startTimerHz (20);
    }

    bool waitForResult (int timeoutMs)
    {
        if (measured != nullptr)
            return true;
        if (worker == nullptr)
            return false;
        const auto until = juce::Time::getMillisecondCounter() + (juce::uint32) std::max (0, timeoutMs);
        while (! worker->finished.load() && juce::Time::getMillisecondCounter() < until)
            juce::Thread::sleep (5);
        if (! worker->finished.load())
            return false;
        timerCallback();
        return measured != nullptr;
    }

    bool cancelNow()
    {
        if (worker == nullptr)
            return false;
        const auto running = ! worker->finished.load();
        stopTimer();
        worker->signalThreadShouldExit();
        worker.reset(); // (joins: the worker sees the exit at its next progress call, about every second of audio)
        bar.setVisible (false);
        return running;
    }

    bool setControl (const juce::String& name, double value)
    {
        for (auto& c : controls)
            if (c->id == name)
            {
                c->slider.setValue (value, juce::sendNotificationSync);
                return true;
            }
        return false;
    }

    double controlValue (const juce::String& name) const
    {
        for (const auto& c : controls)
            if (c->id == name)
                return c->slider.getValue();
        return 0.0;
    }

    juce::String summary() const { return summaryText; }
    int planSize() const noexcept { return tool == Tool::sibilance ? (int) regions.size() : rideSteps; }

    bool applyNow()
    {
        if (measured == nullptr || nothingToDo)
            return false;
        auto& engine = *enginePtr;
        // the clip again (by its id: its index may have moved)
        auto index = src.index;
        const auto& song = engine.getSong();
        if (index < 0 || index >= (int) song.playlist.size() || song.playlist[(std::size_t) index].uid != src.uid)
        {
            index = -1;
            for (std::size_t i = 0; i < song.playlist.size(); ++i)
                if (song.playlist[i].uid == src.uid && src.uid != 0)
                    index = (int) i;
        }
        if (index < 0)
            return false;
        const auto grid = 0.001 * src.rate / src.perTick; // (1 ms in clip ticks)
        const auto plan = cliptools::planToLane (src.lane, src.offset, src.offset + src.length,
                                                 [this] (double tick) { return curve.at (src.secondsAt (tick)); }, grid, 0.1f);
        engine.editSong (undonames::Action::clipEdit, [index, plan] (Song& s) {
            if (index >= (int) s.playlist.size())
                return;
            auto& c = s.playlist[(std::size_t) index];
            auto& e = clipenv::own (s, c);
            e.volume = plan.points;
            e.shown = clipenv::volumeLane;
            if (plan.boostDb > 0.0f)
                c.gain = cliptools::raisedGain (c.gain, plan.boostDb);
        });
        lastPlanPoints = (int) plan.points.size();
        if (tool == Tool::sibilance)
            ui::postHint ({ tr ("Tame sibilance: {0} dips in the clip's volume envelope", { juce::String ((int) regions.size()) }), {}, false, false }, 3000);
        else
            ui::postHint ({ tr ("Level the clip: the clip's volume envelope rides it to {0} LUFS", { juce::String (targetLufs, 1) }), {}, false, false }, 3000);
        if (applied != nullptr)
            applied();
        return true;
    }

    void setEngine (AudioEngine& e) noexcept { enginePtr = &e; }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg2);
        const auto w = (float) getWidth() - 2.0f * pad;
        layoutOf (intro, theme::font (theme::type::body), theme::colour::textPrimary, w).draw (g, introArea.toFloat());
        for (const auto& c : controls)
            layoutOf (c->hint, theme::font (theme::type::small), theme::colour::textSecondary, (float) c->hintArea.getWidth()).draw (g, c->hintArea.toFloat());
        if (! bar.isVisible())
            layoutOf (summaryText, theme::font (theme::type::body, true), theme::colour::textPrimary, w).draw (g, summaryArea.toFloat());
        else
            layoutOf (tr ("Measuring the clip..."), theme::font (theme::type::small), theme::colour::textSecondary, w).draw (g, summaryArea.toFloat());
    }

    void resized() override { layoutHeight(); }

    // the volume change at a time of the analysed audio: what the tool adds, plus the envelope the clip has
    float gainDbAt (double s) const noexcept { return (measured != nullptr ? curve.at (s) : 0.0f) + src.laneDbAt (s); }

    // ---- for the preview
    Source src;
    Tool tool;
    std::shared_ptr<Measured> measured;
    cliptools::GainCurve curve;
    std::vector<cliptools::Region> regions;
    float rangeDb = 6.0f, targetLufs = -18.0f;

private:
    struct Control
    {
        juce::String id, hint;
        juce::Label label;
        juce::Slider slider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
        juce::Rectangle<int> hintArea;
    };

    void addControl (const juce::String& id, const juce::String& name, const juce::String& hint, double lo, double hi, double step, double value,
                     const juce::String& suffix)
    {
        auto c = std::make_unique<Control>();
        c->id = id;
        c->hint = hint;
        c->label.setText (name, juce::dontSendNotification);
        c->label.setFont (theme::font (theme::type::body));
        c->label.setColour (juce::Label::textColourId, theme::colour::textPrimary);
        c->label.setMinimumHorizontalScale (1.0f);
        c->slider.setRange (lo, hi, step);
        c->slider.setValue (value, juce::dontSendNotification);
        c->slider.setDoubleClickReturnValue (true, value);
        c->slider.setTextValueSuffix (suffix);
        c->slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 86, 22);
        c->slider.onValueChange = [this] { replan(); };
        c->slider.setEnabled (false);
        addAndMakeVisible (c->label);
        addAndMakeVisible (c->slider);
        controls.push_back (std::move (c));
    }

    // lays the children out; returns the height they need
    int layoutHeight()
    {
        const auto w = width - 2 * pad;
        auto y = pad;
        const auto introH = heightOf (intro, theme::font (theme::type::body), (float) w);
        introArea = { pad, y, w, introH };
        y += introH + 12;
        preview.setBounds (pad, y, w, previewHeight);
        y += previewHeight + 14;
        auto labelW = 0;
        for (const auto& c : controls)
            labelW = std::max (labelW, (int) std::ceil (juce::GlyphArrangement::getStringWidth (theme::font (theme::type::body), c->label.getText())) + 12);
        labelW = juce::jlimit (90, 200, labelW);
        for (auto& c : controls)
        {
            c->label.setBounds (pad, y, labelW, 26);
            c->slider.setBounds (pad + labelW, y, w - labelW, 26);
            y += 26;
            const auto hintW = w - labelW;
            const auto hintH = heightOf (c->hint, theme::font (theme::type::small), (float) hintW);
            c->hintArea = { pad + labelW, y, hintW, hintH };
            y += hintH + 10;
        }
        y += 4;
        const auto summaryH = std::max (20, heightOf (summaryText.isEmpty() ? juce::String ("M") : summaryText, theme::font (theme::type::body, true), (float) w));
        summaryArea = { pad, y, w, summaryH };
        bar.setBounds (pad, y + 18, w, 14);
        y += std::max (summaryH, 34) + 12;
        const auto buttonW = std::max (96, std::max (apply.getBestWidthForHeight (28), cancel.getBestWidthForHeight (28)) + 24);
        cancel.setBounds (width - pad - buttonW, y, buttonW, 28);
        apply.setBounds (width - pad - 2 * buttonW - 8, y, buttonW, 28);
        y += 28 + pad;
        return y;
    }

    void timerCallback() override
    {
        if (worker == nullptr)
        {
            stopTimer();
            return;
        }
        progressValue = worker->progress.load();
        if (! worker->finished.load())
            return;
        stopTimer();
        auto m = worker->take();
        worker.reset();
        bar.setVisible (false);
        take (std::move (m));
    }

    void take (std::shared_ptr<Measured> m)
    {
        measured = std::move (m);
        if (measured == nullptr)
            return;
        if (tool == Tool::level)
        {
            // the clip as it plays now: its volume and its envelope on each step
            baseGain.assign (measured->level.size(), 0.0f);
            const auto clipDb = 20.0f * std::log10 (std::max (1.0e-6f, src.gain));
            for (std::size_t k = 0; k < baseGain.size(); ++k)
                baseGain[k] = clipDb + src.laneDbAt (((double) k + 0.5) * measured->level.hopSeconds);
            base = cliptools::shortTerm (measured->level, baseGain);
            if (base.integratedLufs > -70.0f)
                setControl ("target", std::round (base.integratedLufs * 2.0f) / 2.0f);
        }
        for (auto& c : controls)
            c->slider.setEnabled (true);
        replan();
    }

    void replan()
    {
        if (measured == nullptr)
            return;
        if (tool == Tool::sibilance)
        {
            cliptools::SibilanceOptions o;
            o.sensitivity = (float) controlValue ("sensitivity");
            o.depthDb = (float) controlValue ("depth");
            o.attackMs = (float) controlValue ("attack");
            o.releaseMs = (float) controlValue ("release");
            regions = cliptools::findSibilance (measured->sibilance, o);
            curve = cliptools::sibilanceCurve (regions, o, src.seconds());
            nothingToDo = regions.empty();
            if (regions.empty())
                summaryText = tr ("No esses found at this sensitivity.");
            else
            {
                auto lo = regions.front().dipDb, hi = lo;
                for (const auto& r : regions)
                {
                    lo = std::min (lo, r.dipDb);
                    hi = std::max (hi, r.dipDb);
                }
                if (regions.size() == 1)
                    summaryText = tr ("One ess found, turned down {0} dB.", { juce::String (lo, 1) });
                else if (hi - lo < 0.05f)
                    summaryText = tr ("{0} esses found, each turned down {1} dB.", { juce::String ((int) regions.size()), juce::String (lo, 1) });
                else
                    summaryText = tr ("{0} esses found, turned down {1} to {2} dB.", { juce::String ((int) regions.size()), juce::String (lo, 1), juce::String (hi, 1) });
            }
            rangeDb = (float) controlValue ("depth");
        }
        else
        {
            cliptools::LevelOptions o;
            o.targetLufs = targetLufs = (float) controlValue ("target");
            o.rangeDb = rangeDb = (float) controlValue ("range");
            o.smoothMs = (float) controlValue ("smoothing");
            const auto ride = cliptools::levelRide (base, o);
            curve = cliptools::levelCurve (ride, measured->level.hopSeconds);
            rideSteps = 0;
            auto lo = 0.0f, hi = 0.0f;
            for (auto v : ride)
            {
                rideSteps += std::abs (v) > 0.5f ? 1 : 0;
                lo = std::min (lo, v);
                hi = std::max (hi, v);
            }
            nothingToDo = base.integratedLufs <= -70.0f || hi - lo < 0.05f;
            if (base.integratedLufs <= -70.0f)
                summaryText = tr ("Nothing to level: the clip is silent.");
            else
            {
                std::vector<float> after (baseGain);
                for (std::size_t k = 0; k < after.size() && k < ride.size(); ++k)
                    after[k] += ride[k];
                const auto now = cliptools::shortTerm (measured->level, after);
                const auto sign = [] (float v) { return (v > 0.0f ? "+" : "") + juce::String (v, 1); };
                summaryText = tr ("Volume rides {0} to {1} dB; loudness {2} to {3} LUFS.",
                                  { sign (lo), sign (hi), juce::String (base.integratedLufs, 1), juce::String (now.integratedLufs, 1) });
                // what planToLane will move into the clip volume: the most the envelope + the ride go over 0 dB
                auto boost = 0.0f;
                for (std::size_t k = 0; k < ride.size(); ++k)
                    boost = std::max (boost, ride[k] + src.laneDbAt (((double) k + 0.5) * measured->level.hopSeconds));
                if (boost > 0.05f)
                    summaryText << " " << tr ("The clip volume goes up {0} dB (the envelope only turns down).", { juce::String (boost, 1) });
            }
        }
        apply.setEnabled (! nothingToDo);
        // (a summary that wraps to another line moves the controls below it)
        const auto h = layoutHeight();
        if (h != getHeight())
        {
            setSize (getWidth(), h);
            if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
                w->setContentComponentSize (getWidth(), h);
        }
        preview.repaint();
        repaint();
    }

    void close()
    {
        if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
            w->exitModalState (0);
    }

    static constexpr int width = 600, pad = 20, previewHeight = 150;
    std::function<void()> applied;
    AudioEngine* enginePtr = nullptr;
    Preview preview;
    std::vector<std::unique_ptr<Control>> controls;
    double progressValue = 0.0;
    juce::ProgressBar bar;
    juce::TextButton apply, cancel;
    juce::String intro, summaryText;
    juce::Rectangle<int> introArea, summaryArea;
    std::unique_ptr<Worker> worker;
    cliptools::ShortTerm base;
    std::vector<float> baseGain;
    int rideSteps = 0, lastPlanPoints = 0;
    bool nothingToDo = true;

    friend class Preview;
};

void Preview::paint (juce::Graphics& g)
{
    using namespace theme::colour;
    const auto r = getLocalBounds().toFloat();
    g.fillAll (bg0);
    g.setColour (border);
    g.drawRect (getLocalBounds());
    const auto* m = panel.measured.get();
    const auto seconds = panel.src.seconds();
    if (m == nullptr || m->peaks.empty() || ! (seconds > 0.0))
    {
        g.setColour (textDisabled);
        g.setFont (theme::font (theme::type::small));
        g.drawText (panel.src.name, r.reduced (8.0f), juce::Justification::topLeft, true);
        return;
    }
    const auto marks = 8.0f; // (the esses' strip on top)
    const auto wave = r.withTrimmedTop (marks + 2.0f).reduced (1.0f, 4.0f);
    const auto mid = wave.getCentreY(), half = wave.getHeight() * 0.5f;
    // the waveform's peak scale: the loudest column, before or after (a levelling boost must not run off the top)
    const auto cols = (int) std::floor (wave.getWidth());
    // each pixel column shows the loudest overview column it covers (one sample of them would alias with the voice's
    // period into a comb)
    std::vector<float> peakOf ((std::size_t) std::max (0, cols), 0.0f);
    for (int x = 0; x < cols; ++x)
    {
        const auto n = m->peaks.size();
        const auto from = std::min (n - 1, (std::size_t) ((double) x / (double) cols * (double) n));
        const auto to = std::max (from + 1, std::min (n, (std::size_t) std::ceil ((double) (x + 1) / (double) cols * (double) n)));
        for (auto i = from; i < to; ++i)
            peakOf[(std::size_t) x] = std::max (peakOf[(std::size_t) x], m->peaks[i]);
    }
    auto top = 1.0e-4f;
    for (int x = 0; x < cols; ++x)
    {
        const auto t = ((double) x + 0.5) / (double) cols * seconds;
        top = std::max (top, peakOf[(std::size_t) x] * std::max (1.0f, std::pow (10.0f, panel.gainDbAt (t) / 20.0f)));
    }
    for (int x = 0; x < cols; ++x)
    {
        const auto t = ((double) x + 0.5) / (double) cols * seconds;
        const auto before = peakOf[(std::size_t) x] / top;
        const auto after = std::min (1.0f, before * std::pow (10.0f, panel.gainDbAt (t) / 20.0f));
        const auto px = wave.getX() + (float) x;
        g.setColour (textSecondary.withAlpha (0.22f));
        g.drawVerticalLine ((int) px, mid - before * half, mid + before * half);
        g.setColour (textSecondary.withAlpha (0.75f));
        g.drawVerticalLine ((int) px, mid - after * half, mid + after * half);
    }
    // the esses
    g.setColour (accent);
    for (const auto& reg : panel.regions)
    {
        const auto x0 = r.getX() + (float) (reg.start / seconds) * r.getWidth(), x1 = r.getX() + (float) (reg.end / seconds) * r.getWidth();
        g.fillRect (juce::Rectangle<float> (x0, r.getY() + 2.0f, std::max (2.0f, x1 - x0), marks - 3.0f));
    }
    // the volume curve: 0 dB on the line at the top (sibilance: dips go down to the depth) or in the middle (level:
    // ± the range)
    const auto span = std::max (1.0f, panel.rangeDb * 1.25f);
    const auto yOf = [&] (float db) {
        if (panel.tool == Tool::sibilance)
            return wave.getY() + 6.0f + (wave.getHeight() - 12.0f) * juce::jlimit (0.0f, 1.0f, -db / span);
        return mid - (half - 6.0f) * juce::jlimit (-1.0f, 1.0f, db / span);
    };
    g.setColour (border.brighter (0.3f));
    g.drawHorizontalLine ((int) std::round (yOf (0.0f)), wave.getX(), wave.getRight());
    juce::Path line;
    for (int x = 0; x <= cols; ++x)
    {
        const auto t = (double) x / (double) std::max (1, cols) * seconds;
        const auto y = yOf (panel.gainDbAt (t));
        if (x == 0)
            line.startNewSubPath (wave.getX(), y);
        else
            line.lineTo (wave.getX() + (float) x, y);
    }
    g.setColour (accent);
    g.strokePath (line, juce::PathStrokeType (1.5f));
    g.setFont (theme::font (theme::type::caption));
    g.setColour (textSecondary);
    g.drawText ("0 dB", juce::Rectangle<float> (wave.getRight() - 44.0f, yOf (0.0f) - 14.0f, 40.0f, 12.0f), juce::Justification::centredRight, false);
}

Panel* panelOf (juce::Component& c)
{
    return dynamic_cast<Panel*> (&c);
}
} // namespace

juce::String titleOf (Tool tool)
{
    return tool == Tool::sibilance ? tr ("Tame sibilance") : tr ("Level the clip");
}

bool canUse (AudioEngine& engine, int clipIndex)
{
    Source s;
    return sourceOf (engine, clipIndex, s);
}

void open (AudioEngine& engine, int clipIndex, Tool tool, std::function<void()> applied)
{
    Source s;
    if (! sourceOf (engine, clipIndex, s))
        return;
    const auto name = s.name;
    auto panel = std::make_unique<Panel> (std::move (s), tool, std::move (applied));
    panel->setEngine (engine);
    panel->start (false);
    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = titleOf (tool) + (name.isNotEmpty() ? " - " + name : juce::String());
    o.content.setOwned (panel.release());
    o.dialogBackgroundColour = theme::colour::bg2;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = false;
    if (auto* w = o.launchAsync())
        keepAboveMainWindow (*w);
}

std::unique_ptr<juce::Component> makePanel (AudioEngine& engine, int clipIndex, Tool tool, bool analyseNow)
{
    Source s;
    if (! sourceOf (engine, clipIndex, s))
        return {};
    auto panel = std::make_unique<Panel> (std::move (s), tool, nullptr);
    panel->setEngine (engine);
    panel->start (analyseNow);
    return panel;
}

bool setControl (juce::Component& panel, const juce::String& name, double value)
{
    auto* p = panelOf (panel);
    return p != nullptr && p->setControl (name, value);
}

double controlValue (juce::Component& panel, const juce::String& name)
{
    auto* p = panelOf (panel);
    return p != nullptr ? p->controlValue (name) : 0.0;
}

juce::String summaryOf (juce::Component& panel)
{
    auto* p = panelOf (panel);
    return p != nullptr ? p->summary() : juce::String();
}

int planSize (juce::Component& panel)
{
    auto* p = panelOf (panel);
    return p != nullptr ? p->planSize() : 0;
}

bool applyPanel (juce::Component& panel)
{
    auto* p = panelOf (panel);
    return p != nullptr && p->applyNow();
}

bool waitForAnalysis (juce::Component& panel, int timeoutMs)
{
    auto* p = panelOf (panel);
    return p != nullptr && p->waitForResult (timeoutMs);
}

bool cancelPanel (juce::Component& panel)
{
    auto* p = panelOf (panel);
    return p != nullptr && p->cancelNow();
}
} // namespace lynx::ui::cliptoolsdlg
