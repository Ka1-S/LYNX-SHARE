#include "ui/GlobalSamplerWindow.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include "core/AudioEdit.h"
#include "core/GlobalSampler.h"
#include "core/MixerOps.h"
#include "core/RollingAudioLog.h"
#include "core/WaveAnalysis.h"
#include "engine/AudioEngine.h"
#include "engine/SafeText.h"
#include "engine/SafeWrite.h"
#include "engine/SampleLibrary.h"
#include "ui/BrowserComponent.h"
#include "ui/I18n.h"
#include "ui/Theme.h"
#include "ui/ToolWindow.h"
#include "ui/WaveformView.h"
#include "ui/WorkflowExtras.h"

namespace lynx::globalsamplerui
{
namespace
{
namespace ae = audioedit;
constexpr const char* windowKey = "globalsampler";
constexpr int barHeight = 36, hintHeight = 22;

juce::Font smallFont() { return theme::font (theme::type::small); }

juce::DragAndDropContainer* containerIn (juce::Component& c, int depth)
{
    if (auto* d = dynamic_cast<juce::DragAndDropContainer*> (&c))
        return d;
    if (depth > 0)
        for (auto* child : c.getChildren())
            if (auto* d = containerIn (*child, depth - 1))
                return d;
    return nullptr;
}

// The strip: what was kept, from the oldest frame (left) to the newest (right); a drag selects, a drag from inside the
// selection takes it out
class Strip final : public juce::Component
{
public:
    std::function<juce::File()> writeSelection;
    std::function<void()> selectionChanged;

    void setAudio (std::shared_ptr<RollingAudioLog::Dump> d)
    {
        dump = std::move (d);
        summary = {};
        if (dump != nullptr && ! dump->left.empty())
            summary = wave::analyse (dump->left.data(), dump->right.data(), dump->left.size(), dump->rate);
        selStart = selEnd = 0;
        fit();
        repaint();
    }

    long long frames() const noexcept { return dump != nullptr ? (long long) dump->left.size() : 0; }
    double rate() const noexcept { return dump != nullptr ? dump->rate : 0.0; }
    long long selectionStart() const noexcept { return std::min (selStart, selEnd); }
    long long selectionEnd() const noexcept { return std::max (selStart, selEnd); }
    bool hasSelection() const noexcept { return selectionEnd() - selectionStart() > 0; }
    const RollingAudioLog::Dump* audio() const noexcept { return dump.get(); }

    void select (long long from, long long to)
    {
        selStart = std::clamp (from, 0LL, frames());
        selEnd = std::clamp (to, 0LL, frames());
        repaint();
        if (selectionChanged)
            selectionChanged();
    }

    // the width that shows every frame at the current zoom (never narrower than the view)
    void fit()
    {
        const auto viewWidth = std::max (1, getParentWidth());
        if (framesPerPixel <= 0.0 || frames() == 0)
            framesPerPixel = frames() > 0 ? (double) frames() / viewWidth : 1.0;
        setSize (std::max (viewWidth, (int) std::ceil ((double) frames() / framesPerPixel)), std::max (40, getParentHeight()));
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg1);
        if (frames() == 0)
        {
            g.setColour (theme::colour::textSecondary);
            g.setFont (smallFont());
            g.drawText (tr ("Nothing kept yet: play something, then press Show now"), getLocalBounds().reduced (12), juce::Justification::centredLeft);
            return;
        }
        if (hasSelection())
        {
            const auto x0 = (float) (selectionStart() / framesPerPixel), x1 = (float) (selectionEnd() / framesPerPixel);
            g.setColour (theme::colour::accent.withAlpha (0.22f));
            g.fillRect (juce::Rectangle<float> (x0, 0.0f, std::max (1.0f, x1 - x0), (float) getHeight()));
        }
        if (summary.frames > 0)
            ui::paintWaveform (g, getLocalBounds().toFloat().reduced (0.0f, 4.0f), summary, 0.0, framesPerPixel,
                               ui::currentWaveStyle (theme::colour::accent));
        // a line each second, with its time back from the newest frame
        g.setColour (theme::colour::border.withAlpha (0.5f));
        g.setFont (smallFont());
        const auto seconds = (int) ((double) frames() / std::max (1.0, rate()));
        const auto step = (rate() / framesPerPixel) < 40.0 ? 10 : (rate() / framesPerPixel) < 120.0 ? 5 : 1;
        for (int s = 0; s <= seconds; s += step)
        {
            const auto x = (float) (((double) frames() - s * rate()) / framesPerPixel);
            g.drawVerticalLine ((int) x, 0.0f, (float) getHeight());
            g.drawText ("-" + juce::String (s) + " s", juce::Rectangle<float> (x + 3.0f, 2.0f, 60.0f, 14.0f), juce::Justification::centredLeft);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto at = frameAt (e.x);
        draggingOut = hasSelection() && at >= selectionStart() && at < selectionEnd();
        if (! draggingOut)
        {
            anchor = at;
            select (at, at);
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (draggingOut)
        {
            if (e.getDistanceFromDragStart() > 4 && ! outStarted)
            {
                outStarted = true;
                dragOut();
            }
            return;
        }
        select (anchor, frameAt (e.x));
    }

    void mouseUp (const juce::MouseEvent&) override { draggingOut = outStarted = false; }
    void mouseDoubleClick (const juce::MouseEvent&) override { select (0, frames()); }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (! (e.mods.isCtrlDown() || e.mods.isCommandDown()))
        {
            juce::Component::mouseWheelMove (e, w); // (the view scrolls)
            return;
        }
        const auto under = frameAt (e.x);
        framesPerPixel = std::clamp (framesPerPixel * (w.deltaY > 0 ? 0.8 : 1.25), 1.0, std::max (1.0, (double) frames() / 100.0));
        fit();
        if (auto* view = findParentComponentOfClass<juce::Viewport>())
            view->setViewPosition ((int) (under / framesPerPixel) - (e.x - view->getViewPositionX()), 0);
        repaint();
    }

private:
    long long frameAt (int x) const noexcept { return std::clamp ((long long) std::llround (x * framesPerPixel), 0LL, frames()); }

    void dragOut()
    {
        auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this);
        for (int i = 0; container == nullptr && i < juce::Desktop::getInstance().getNumComponents(); ++i) // (a window of its own)
            if (auto* top = juce::Desktop::getInstance().getComponent (i))
                container = containerIn (*top, 3);
        if (container == nullptr || ! writeSelection)
            return;
        const auto file = writeSelection();
        if (file == juce::File {})
            return;
        container->startDragging (juce::String (BrowserComponent::dragDescription) + "|" + file.getFullPathName(), this, juce::ScaledImage(), true);
    }

    std::shared_ptr<RollingAudioLog::Dump> dump;
    wave::Summary summary;
    double framesPerPixel = 0.0;
    long long selStart = 0, selEnd = 0, anchor = 0;
    bool draggingOut = false, outStarted = false;
};

class Panel final : public juce::Component, private juce::Timer
{
public:
    explicit Panel (AudioEngine& e) : engine (e)
    {
        setComponentID ("globalsampler.panel");
        keep.setButtonText (tr ("Keep the last seconds (LYNX)"));
        keep.setComponentID ("globalsampler.keep");
        keep.setToggleState (globalsampler::wanted().load(), juce::dontSendNotification);
        keep.onClick = [this] {
            workflowextras::setExtra ("tools.globalSampler", keep.getToggleState());
            update();
        };
        addAndMakeVisible (keep);

        source.setComponentID ("globalsampler.track");
        source.setTooltip (tr ("What is kept: what leaves the Master, or one mixer track after its fader"));
        fillSources();
        source.onChange = [this] {
            globalsampler::track().store (std::max (0, source.getSelectedId() - 1));
            globalsampler::changed();
            if (globalsampler::persist())
                globalsampler::persist()();
            update();
        };
        addAndMakeVisible (source);

        length.setComponentID ("globalsampler.length");
        for (const auto s : globalsampler::lengths)
            length.addItem (tr ("{0} seconds", { juce::String (s) }), s);
        length.setSelectedId (globalsampler::seconds().load(), juce::dontSendNotification);
        length.onChange = [this] {
            globalsampler::seconds().store (length.getSelectedId());
            globalsampler::changed();
            if (globalsampler::persist())
                globalsampler::persist()();
        };
        addAndMakeVisible (length);

        show.setButtonText (tr ("Show now"));
        show.setComponentID ("globalsampler.show");
        show.onClick = [this] { refresh(); };
        addAndMakeVisible (show);

        status.setFont (smallFont());
        status.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        addAndMakeVisible (status);
        hint.setFont (smallFont());
        hint.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        hint.setText (tr ("[LMB] drag to select, then drag the selection onto the Playlist  [2xLMB] all  [Ctrl+wheel] zoom"), juce::dontSendNotification);
        addAndMakeVisible (hint);

        strip.setComponentID ("globalsampler.strip");
        strip.writeSelection = [this] { return writeSelection(); };
        strip.selectionChanged = [this] { update(); };
        view.setViewedComponent (&strip, false);
        view.setScrollBarsShown (false, true);
        addAndMakeVisible (view);

        setSize (900, 260);
        refresh();
        startTimer (1500);
    }

    ~Panel() override { view.setViewedComponent (nullptr, false); }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8);
        auto bar = r.removeFromTop (barHeight).reduced (0, 4);
        keep.setBounds (bar.removeFromLeft (250));
        source.setBounds (bar.removeFromLeft (220).reduced (4, 0));
        length.setBounds (bar.removeFromLeft (130).reduced (4, 0));
        show.setBounds (bar.removeFromLeft (100).reduced (4, 0));
        status.setBounds (bar.reduced (6, 0));
        hint.setBounds (r.removeFromBottom (hintHeight));
        view.setBounds (r);
        strip.fit();
    }

    void refresh()
    {
        auto dump = std::make_shared<RollingAudioLog::Dump>();
        if (! engine.getGlobalSampler().dump (*dump))
            dump = nullptr;
        const auto atEnd = view.getViewPositionX() + view.getViewWidth() >= strip.getWidth() - 2;
        strip.setAudio (std::move (dump));
        if (atEnd) // (the newest sound stays in view)
            view.setViewPosition (std::max (0, strip.getWidth() - view.getViewWidth()), 0);
        update();
    }

    juce::File writeSelection()
    {
        const auto* d = strip.audio();
        if (d == nullptr || ! strip.hasSelection())
            return {};
        ae::Document doc;
        doc.audio.sampleRate = d->rate;
        const auto from = (std::size_t) strip.selectionStart(), to = (std::size_t) strip.selectionEnd();
        doc.audio.channels = { std::vector<float> (d->left.begin() + (std::ptrdiff_t) from, d->left.begin() + (std::ptrdiff_t) to),
                               std::vector<float> (d->right.begin() + (std::ptrdiff_t) from, d->right.begin() + (std::ptrdiff_t) to) };
        auto folder = engine.getRecordingFolder();
        if (folder == juce::File() || ! folder.createDirectory())
            folder = AudioEngine::defaultRecordingFolder();
        folder.createDirectory();
        const auto file = folder.getNonexistentChildFile ("Global sampler " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S"), ".wav", false);
        const auto bytes = ae::encodeWav (doc, ae::WavFormat::float32);
        if (! safewrite::replaceWithData (file, bytes.data(), bytes.size()))
            return {};
        engine.getSampleLibrary().forget (file.getFullPathName());
        lastWritten = file;
        return file;
    }

    Strip& getStrip() noexcept { return strip; }

private:
    void fillSources()
    {
        source.clear (juce::dontSendNotification);
        const auto& song = engine.getSong();
        source.addItem (tr ("Master"), 1);
        for (int t = 1; t < (int) song.mixer.size(); ++t)
            source.addItem (juce::String (t) + "  " + utf8text::toJuce (mixerops::insertDisplayName (song, t)), t + 1);
        source.setSelectedId (globalsampler::track().load() + 1, juce::dontSendNotification);
        if (source.getSelectedId() == 0)
            source.setSelectedId (1, juce::dontSendNotification);
    }

    void update()
    {
        const auto on = globalsampler::wanted().load();
        keep.setToggleState (on, juce::dontSendNotification);
        juce::String text;
        if (! on)
            text = tr ("Off: nothing is kept. Switch it on to keep the last seconds from now on");
        else if (strip.frames() == 0)
            text = tr ("Keeping the last {0} seconds", { juce::String (globalsampler::seconds().load()) });
        else
            text = tr ("Shows {0} s", { juce::String ((double) strip.frames() / std::max (1.0, strip.rate()), 1) })
                   + (strip.hasSelection() ? "  ·  " + tr ("selected {0} s", { juce::String ((double) (strip.selectionEnd() - strip.selectionStart()) / std::max (1.0, strip.rate()), 2) }) : juce::String());
        status.setText (text, juce::dontSendNotification);
    }

    void timerCallback() override
    {
        // the view follows the sound while nothing is selected and no button is held over it
        if (isShowing() && globalsampler::wanted().load() && ! strip.hasSelection() && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
            refresh();
    }

    AudioEngine& engine;
    juce::ToggleButton keep;
    juce::ComboBox source, length;
    juce::TextButton show;
    juce::Label status, hint;
    juce::Viewport view;
    Strip strip;
    juce::File lastWritten;
};
} // namespace

std::unique_ptr<juce::Component> makePanel (AudioEngine& engine)
{
    return std::make_unique<Panel> (engine);
}

void open (AudioEngine& engine)
{
    if (auto* w = findToolWindow (windowKey))
    {
        w->toFront (true);
        if (auto* panel = dynamic_cast<Panel*> (w->getContentComponent()))
            panel->refresh();
        return;
    }
    openToolWindow (makePanel (engine), tr ("Global sampler"), windowKey, true);
}

StateForCheck stateForCheck (juce::Component& c)
{
    StateForCheck s;
    if (auto* panel = dynamic_cast<Panel*> (&c))
    {
        s.frames = panel->getStrip().frames();
        s.rate = panel->getStrip().rate();
        s.selectionStart = panel->getStrip().selectionStart();
        s.selectionEnd = panel->getStrip().selectionEnd();
    }
    return s;
}

void refreshForCheck (juce::Component& c)
{
    if (auto* panel = dynamic_cast<Panel*> (&c))
        panel->refresh();
}

void selectForCheck (juce::Component& c, long long from, long long to)
{
    if (auto* panel = dynamic_cast<Panel*> (&c))
        panel->getStrip().select (from, to);
}

juce::File writeSelectionForCheck (juce::Component& c)
{
    auto* panel = dynamic_cast<Panel*> (&c);
    return panel != nullptr ? panel->writeSelection() : juce::File();
}
} // namespace lynx::globalsamplerui
