#include "ui/SlicePreview.h"

#include <algorithm>
#include <atomic>
#include <cmath>

#include "core/Slicer.h"
#include "engine/AudioEngine.h"
#include "ui/I18n.h"
#include "ui/SmartJob.h"
#include "ui/Theme.h"
#include "ui/WindowHints.h"
#include "ui/WindowOwner.h"

namespace lynx::ui
{
namespace
{
std::atomic<float>& lastSensitivity()
{
    static std::atomic<float> v { defaultSliceSensitivity };
    return v;
}

// The waveform with the slice markers; a click on a slice plays it
class SliceWave final : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::vector<std::pair<float, float>> peaks; // min, max per column
    std::vector<float> slices;                  // starts (fractions)
    float regionStart = 0.0f, regionEnd = 1.0f;
    int playing = -1;                           // the slice last played (drawn lighter)
    std::function<void (int)> onPlay;

    void paint (juce::Graphics& g) override
    {
        using namespace theme::colour;
        const auto r = getLocalBounds().toFloat();
        g.setColour (bg0);
        g.fillRoundedRectangle (r, 3.0f);
        const auto xOf = [&r] (float f) { return r.getX() + std::clamp (f, 0.0f, 1.0f) * r.getWidth(); };
        if (playing >= 0 && playing < (int) slices.size())
        {
            const auto to = playing + 1 < (int) slices.size() ? slices[(std::size_t) playing + 1] : 1.0f;
            g.setColour (accentMuted.withAlpha (0.45f));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xOf (slices[(std::size_t) playing]), r.getY() + 1.0f, xOf (to), r.getBottom() - 1.0f));
        }
        if (! peaks.empty())
        {
            g.setColour (textSecondary);
            const auto mid = r.getCentreY(), half = r.getHeight() * 0.42f;
            const auto w = r.getWidth() / (float) peaks.size();
            for (std::size_t i = 0; i < peaks.size(); ++i)
                g.fillRect (r.getX() + (float) i * w, mid - peaks[i].second * half, std::max (1.0f, w), std::max (1.0f, (peaks[i].second - peaks[i].first) * half));
        }
        // outside the channel's played region: dimmed
        g.setColour (bg0.withAlpha (0.6f));
        if (regionStart > 0.0f)
            g.fillRect (r.withRight (xOf (regionStart)));
        if (regionEnd < 1.0f)
            g.fillRect (r.withLeft (xOf (regionEnd)));
        g.setFont (theme::font (theme::type::caption));
        for (std::size_t i = 0; i < slices.size(); ++i)
        {
            const auto x = xOf (slices[i]);
            g.setColour (accent);
            g.fillRect (x, r.getY(), 1.0f, r.getHeight());
            if (slices.size() <= 96) // (numbers only while they can be read)
            {
                g.setColour (textPrimary);
                g.drawText (juce::String ((int) i + 1), juce::Rectangle<float> (x + 2.0f, r.getY() + 1.0f, 24.0f, 12.0f), juce::Justification::topLeft, false);
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (slices.empty() || getWidth() <= 0)
            return;
        const auto f = (float) e.x / (float) getWidth();
        int at = 0;
        for (std::size_t i = 0; i < slices.size(); ++i)
            if (slices[i] <= f)
                at = (int) i;
        playing = at;
        repaint();
        if (onPlay)
            onPlay (at);
    }
};

class SlicePreviewPanel final : public juce::Component
{
public:
    SlicePreviewPanel (AudioEngine& e, SlicePreviewRequest r, onsetdetect::Curve c) : engine (e), request (std::move (r)), curve (std::move (c))
    {
        wave.regionStart = request.regionStart;
        wave.regionEnd = request.regionEnd;
        wave.setTooltip (tr ("Click a slice to hear it"));
        wave.onPlay = [this] (int i) { play (i); };
        addAndMakeVisible (wave);

        caption.setText (tr ("Sensitivity"), juce::dontSendNotification);
        caption.setFont (theme::font (theme::type::body));
        addAndMakeVisible (caption);
        sensitivity.setSliderStyle (juce::Slider::LinearHorizontal);
        sensitivity.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
        sensitivity.setRange (0.0, 100.0, 1.0);
        sensitivity.setTextValueSuffix (" %");
        sensitivity.setValue (std::round (lastSensitivity().load() * 100.0f), juce::dontSendNotification);
        sensitivity.setTooltip (tr ("Higher: more slices (softer hits too)"));
        sensitivity.onValueChange = [this] { update(); };
        addAndMakeVisible (sensitivity);
        count.setFont (theme::font (theme::type::body));
        count.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (count);

        ok.setButtonText (tr ("OK"));
        cancel.setButtonText (tr ("Cancel"));
        ok.onClick = [this] { finish (true); };
        cancel.onClick = [this] { finish (false); };
        addAndMakeVisible (ok);
        addAndMakeVisible (cancel);

        makePeaks();
        update();
        setSize (640, 236);
    }

    ~SlicePreviewPanel() override
    {
        if (played)
            engine.previewSample (nullptr);
    }

    int setSensitivity (float v)
    {
        sensitivity.setValue (std::round (std::clamp (v, 0.0f, 1.0f) * 100.0f), juce::sendNotificationSync);
        return (int) wave.slices.size();
    }
    const std::vector<float>& slices() const noexcept { return wave.slices; }

    void finish (bool commit)
    {
        if (done)
            return;
        done = true;
        if (commit)
        {
            lastSensitivity() = (float) sensitivity.getValue() / 100.0f;
            if (request.commit)
                request.commit (wave.slices);
        }
        if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
            w->exitModalState (commit ? 1 : 0);
    }

    void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12, 10);
        auto buttons = r.removeFromBottom (28);
        cancel.setBounds (buttons.removeFromRight (90));
        buttons.removeFromRight (8);
        ok.setBounds (buttons.removeFromRight (90));
        r.removeFromBottom (10);
        auto row = r.removeFromBottom (24);
        caption.setBounds (row.removeFromLeft (juce::jmax (90, juce::GlyphArrangement::getStringWidthInt (caption.getFont(), caption.getText()) + 12)));
        count.setBounds (row.removeFromRight (110));
        sensitivity.setBounds (row.withTrimmedRight (8));
        r.removeFromBottom (8);
        wave.setBounds (r);
    }

private:
    void makePeaks()
    {
        const auto& s = *request.sample;
        const auto frames = s.frames();
        wave.peaks.assign (480, { 0.0f, 0.0f });
        if (frames == 0)
            return;
        const auto* l = s.leftData();
        const auto* rr = s.isStereo() ? s.rightData() : l;
        float top = 1.0e-6f;
        for (std::size_t c = 0; c < wave.peaks.size(); ++c)
        {
            const auto from = frames * c / wave.peaks.size(), to = std::max (from + 1, frames * (c + 1) / wave.peaks.size());
            float lo = 0.0f, hi = 0.0f;
            const auto step = std::max<std::size_t> (1, (to - from) / 512);
            for (auto i = from; i < to && i < frames; i += step)
            {
                const auto v = 0.5f * (l[i] + rr[i]);
                lo = std::min (lo, v);
                hi = std::max (hi, v);
            }
            wave.peaks[c] = { lo, hi };
            top = std::max ({ top, -lo, hi });
        }
        for (auto& p : wave.peaks) // (a quiet sample fills the view)
            p = { p.first / top, p.second / top };
    }

    void update()
    {
        wave.slices = detectSlices (*request.sample, curve, (float) sensitivity.getValue() / 100.0f, request.maxSlices);
        wave.playing = -1;
        count.setText (tr ("{0} slices", { juce::String ((int) wave.slices.size()) }), juce::dontSendNotification);
        wave.repaint();
    }

    void play (int i)
    {
        const auto& s = *request.sample;
        const auto frames = (std::int64_t) s.frames();
        if (i < 0 || i >= (int) wave.slices.size() || frames <= 0)
            return;
        const auto from = std::clamp ((std::int64_t) std::llround ((double) wave.slices[(std::size_t) i] * (double) frames), (std::int64_t) 0, frames);
        const auto to = i + 1 < (int) wave.slices.size()
                            ? std::clamp ((std::int64_t) std::llround ((double) wave.slices[(std::size_t) i + 1] * (double) frames), from, frames)
                            : frames;
        if (to <= from)
            return;
        auto part = std::make_shared<SampleData>();
        part->sampleRate = s.sampleRate;
        part->left.assign (s.leftData() + from, s.leftData() + to);
        if (s.isStereo())
            part->right.assign (s.rightData() + from, s.rightData() + to);
        engine.previewSample (std::move (part));
        played = true;
    }

    AudioEngine& engine;
    SlicePreviewRequest request;
    onsetdetect::Curve curve;
    SliceWave wave;
    juce::Label caption, count;
    juce::Slider sensitivity;
    juce::TextButton ok, cancel;
    bool done = false, played = false;
};
} // namespace

float lastSliceSensitivity() noexcept
{
    return lastSensitivity().load();
}

void showSlicePreview (AudioEngine& engine, SlicePreviewRequest request)
{
    if (request.sample == nullptr || request.sample->frames() == 0)
        return;
    auto curve = std::make_shared<onsetdetect::Curve>();
    const auto inlineJobs = smartJobsInline();
    runSmartJob (request.title, tr ("Finding the slices..."),
                 [sample = request.sample, curve] (const SmartJobContext& context) { *curve = sliceCurve (*sample, context.cancelled); },
                 [&engine, request, curve, inlineJobs]() mutable {
                     if (inlineJobs) // (checks and routes: no window, the default slices at once)
                     {
                         if (request.commit)
                             request.commit (detectSlices (*request.sample, *curve, defaultSliceSensitivity, request.maxSlices));
                         return;
                     }
                     juce::DialogWindow::LaunchOptions o;
                     o.dialogTitle = request.title;
                     o.content.setOwned (new SlicePreviewPanel (engine, std::move (request), std::move (*curve)));
                     o.dialogBackgroundColour = theme::colour::bg2;
                     o.escapeKeyTriggersCloseButton = true;
                     o.useNativeTitleBar = true;
                     o.resizable = false;
                     if (auto* w = windowhints::launchAsync (o))
                         keepAboveMainWindow (*w);
                 });
}

std::unique_ptr<juce::Component> makeSlicePreviewPanel (AudioEngine& engine, SlicePreviewRequest request)
{
    if (request.sample == nullptr)
        return nullptr;
    auto curve = sliceCurve (*request.sample);
    return std::make_unique<SlicePreviewPanel> (engine, std::move (request), std::move (curve));
}

int setSlicePreviewSensitivity (juce::Component& panel, float sensitivity)
{
    auto* p = dynamic_cast<SlicePreviewPanel*> (&panel);
    return p != nullptr ? p->setSensitivity (sensitivity) : 0;
}

std::vector<float> slicePreviewSlices (juce::Component& panel)
{
    auto* p = dynamic_cast<SlicePreviewPanel*> (&panel);
    return p != nullptr ? p->slices() : std::vector<float> {};
}

void pressSlicePreview (juce::Component& panel, bool ok)
{
    if (auto* p = dynamic_cast<SlicePreviewPanel*> (&panel))
        p->finish (ok);
}
} // namespace lynx::ui
