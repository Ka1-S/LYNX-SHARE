#include "ui/WindowHints.h"
#include "ui/TempoDetectionDialog.h"

#include "core/TempoDetect.h"
#include "core/TempoDialog.h"
#include "ui/I18n.h"
#include "ui/SmartJob.h"
#include "ui/Theme.h"
#include "ui/WindowOwner.h"

namespace lynx::ui
{
namespace
{
// FL's dialog (shot PL-8): a darker text panel with a large "?" on its left, then the choices as a column of
// equal buttons centred under it
// round 190zk-C: the sample with the beats a tempo gives (beat 0 at its start)
class BeatStrip final : public juce::Component
{
public:
    std::vector<std::pair<float, float>> peaks;
    double seconds = 0.0, bpm = 0.0;
    int beatsPerBar = 4;
    juce::String caption;

    void paint (juce::Graphics& g) override
    {
        using namespace theme::colour;
        const auto r = getLocalBounds().toFloat();
        g.setColour (bg0);
        g.fillRoundedRectangle (r, 3.0f);
        if (! peaks.empty())
        {
            g.setColour (textSecondary.withAlpha (0.8f));
            const auto mid = r.getCentreY(), half = r.getHeight() * 0.42f;
            const auto w = r.getWidth() / (float) peaks.size();
            for (std::size_t i = 0; i < peaks.size(); ++i)
                g.fillRect (r.getX() + (float) i * w, mid - peaks[i].second * half, std::max (1.0f, w), std::max (1.0f, (peaks[i].second - peaks[i].first) * half));
        }
        if (bpm > 0.0 && seconds > 0.0)
        {
            const auto beat = 60.0 / bpm;
            const auto px = (double) r.getWidth() * beat / seconds;
            const auto perBar = std::max (1, beatsPerBar);
            if (px * perBar >= 4.0)
                for (int k = 0; (double) k * beat <= seconds + 1.0e-9; ++k)
                {
                    const auto bar = k % perBar == 0;
                    if (! bar && px < 5.0)
                        continue;
                    const auto x = r.getX() + (float) ((double) k * beat / seconds) * r.getWidth();
                    g.setColour (bar ? accent.withAlpha (0.65f) : textPrimary.withAlpha (0.25f));
                    g.fillRect (x, r.getY() + 1.0f, 1.0f, r.getHeight() - 2.0f);
                }
        }
        g.setColour (textSecondary);
        g.setFont (theme::font (theme::type::caption));
        g.drawText (caption, getLocalBounds().reduced (6, 3), juce::Justification::topLeft, false);
    }
};

class TempoDetectionPanel final : public juce::Component
{
public:
    explicit TempoDetectionPanel (TempoDetectionRequest r) : request (std::move (r))
    {
        if (tempopreview::shown && request.sample != nullptr && request.sample->frames() > 0 && request.sample->sampleRate > 0.0)
        {
            const auto& s = *request.sample;
            const auto frames = s.frames();
            strip.seconds = (double) frames / s.sampleRate;
            strip.peaks.assign (480, { 0.0f, 0.0f });
            float top = 1.0e-6f;
            for (std::size_t c = 0; c < strip.peaks.size(); ++c)
            {
                const auto from = frames * c / strip.peaks.size(), to = std::max (from + 1, frames * (c + 1) / strip.peaks.size());
                float lo = 0.0f, hi = 0.0f;
                const auto step = std::max<std::size_t> (1, (to - from) / 512);
                for (auto i = from; i < to && i < frames; i += step)
                {
                    const auto v = s.isStereo() ? 0.5f * (s.leftData()[i] + s.rightData()[i]) : s.leftData()[i];
                    lo = std::min (lo, v);
                    hi = std::max (hi, v);
                }
                strip.peaks[c] = { lo, hi };
                top = std::max ({ top, -lo, hi });
            }
            for (auto& p : strip.peaks)
                p = { p.first / top, p.second / top };
            addAndMakeVisible (strip);
            showBeats (0.0);
        }
        text.setReadOnly (true);
        text.setMultiLine (true);
        text.setCaretVisible (false);
        text.setScrollbarsShown (false);
        text.setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
        text.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
        text.setColour (juce::TextEditor::textColourId, theme::colour::textPrimary);
        text.setFont (juce::Font (theme::font (theme::px (15.0f))));
        text.setIndents (0, 0);
        addAndMakeVisible (text);
        rebuild();
        // round 190wr (audit W2 X3): the estimate on a worker (seconds for a whole song), the dialog's text and buttons
        // when it is there; Cancel leaves the dialog without an estimate, as for a sample with no steady tempo
        const auto sample = request.sample;
        if (sample != nullptr && sample->frames() > 0 && sample->sampleRate > 0.0)
        {
            seconds = (double) sample->frames() / sample->sampleRate;
            auto found = std::make_shared<tempodetect::Result>();
            juce::Component::SafePointer<TempoDetectionPanel> safe (this);
            runSmartJob (tr ("Tempo detection"), tr ("Detecting the tempo..."),
                         [sample, found] (const SmartJobContext&) {
                             *found = tempodetect::detect (sample->leftData(), sample->isStereo() ? sample->rightData() : nullptr, sample->frames(), sample->sampleRate);
                         },
                         [safe, found] {
                             if (safe != nullptr)
                             {
                                 safe->estimate = *found;
                                 safe->rebuild();
                             }
                         });
        }
    }

    // the text and the buttons for the estimate as it is now
    void rebuild()
    {
        juce::String body = tr ("Please select the tempo range (in BPM) this sample is the most likely to be in, or choose to keep the tempo this sample is currently assigned to.");
        if (! request.hasTempoInfo)
            body << "\n\n"
                 << (estimate.bpm > 0.0 ? tr ("This sample did not come with tempo information, so it is advised that you select a range if the estimated tempo ({0} BPM, {1} beats) doesn't look correct.",
                                              { juce::String (tempodlg::bpmText (estimate.bpm)), juce::String (tempodlg::bpmText (estimate.beats)) })
                                        : tr ("This sample did not come with tempo information, so it is advised that you select a range."));
        body << "\n\n" << tr ("If you simply wish to synchronize this sample with the project, select the project's tempo.") << "\n\n"
             << tr ("If you believe this sample should not be tempo-synchronized, select no tempo.");
        text.setText (body, false);
        showBeats (0.0);

        buttons.clear();
        choices.clear();
        for (const auto& b : tempodlg::buttons (estimate.bpm, request.projectBpm))
        {
            auto* button = buttons.add (new juce::TextButton (label (b)));
            button->onClick = [this, b] { choose (b); };
            button->addMouseListener (this, false); // (round 190zk-C: pointing at it shows its beats)
            addAndMakeVisible (button);
            choices.push_back (b);
        }
        const auto height = panelHeight + stripHeight() + 14 + (int) choices.size() * 37 + 8;
        if (auto* w = findParentComponentOfClass<juce::DialogWindow>(); w != nullptr && getHeight() != height)
            w->setContentComponentSize (552, height);
        else
            setSize (552, height);
        resized();
    }

    static juce::String label (const tempodlg::Button& b)
    {
        switch (b.choice)
        {
            case tempodlg::Choice::estimated: return tr ("{0} (estimated)", { juce::String (tempodlg::bpmText (b.bpm)) });
            case tempodlg::Choice::range: return tr ("{0} to {1}", { juce::String (tempodlg::bpmText (b.low)), juce::String (tempodlg::bpmText (b.high)) });
            case tempodlg::Choice::typeBpm: return tr ("Type in (BPM)");
            case tempodlg::Choice::typeBeats: return tr ("Type in (beats)");
            case tempodlg::Choice::project: return tr ("{0} (project)", { juce::String (tempodlg::bpmText (b.bpm)) });
            case tempodlg::Choice::noTempo: return tr ("No tempo");
        }
        return {};
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg2);
        g.setColour (theme::colour::bg3);
        g.fillRect (panel);
        g.setColour (theme::colour::textSecondary.withAlpha (0.55f));
        g.setFont (theme::font (theme::px (64.0f), true));
        g.drawText ("?", panel.withWidth (80).withTrimmedTop (8).removeFromTop (80), juce::Justification::centred, false);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        panel = r.removeFromTop (panelHeight);
        text.setBounds (panel.withTrimmedLeft (88).withTrimmedRight (16).withTrimmedTop (18).withTrimmedBottom (8));
        if (stripHeight() > 0)
            strip.setBounds (r.removeFromTop (stripHeight()).reduced (16, 0).withTrimmedTop (10));
        r.removeFromTop (14);
        for (auto* b : buttons)
        {
            b->setBounds (r.removeFromTop (31).withSizeKeepingCentre (104, 31).reduced (0, 2));
            r.removeFromTop (6);
        }
    }

    // a click: what the choice gives the sample; returns the button's text
    juce::String press (int index)
    {
        if (index < 0 || index >= (int) choices.size())
            return {};
        const auto b = choices[(std::size_t) index];
        if (b.choice != tempodlg::Choice::typeBpm && b.choice != tempodlg::Choice::typeBeats)
            choose (b);
        return label (b);
    }

private:
    int stripHeight() const { return strip.isVisible() ? 62 : 0; }

    // the beats of `bpm` (0: the estimate) on the strip
    void showBeats (double bpm)
    {
        if (! strip.isVisible())
            return;
        if (bpm <= 0.0)
            bpm = estimate.bpm;
        strip.bpm = bpm;
        strip.caption = bpm > 0.0 ? tr ("Beats at {0} BPM", { juce::String (tempodlg::bpmText (bpm)) }) : juce::String();
        strip.repaint();
    }
    void mouseEnter (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < buttons.size() && i < (int) choices.size(); ++i)
            if (e.eventComponent == buttons[i])
            {
                const auto& b = choices[(std::size_t) i];
                showBeats (b.choice == tempodlg::Choice::estimated || b.choice == tempodlg::Choice::project ? b.bpm : 0.0);
            }
    }
    void mouseExit (const juce::MouseEvent&) override { showBeats (0.0); }

    BeatStrip strip; // (round 190zk-C)

    void close()
    {
        if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
            w->exitModalState (0);
    }

    void finish (double beats)
    {
        if (request.apply != nullptr)
            request.apply (beats);
        close();
    }

    void choose (const tempodlg::Button& b)
    {
        switch (b.choice)
        {
            case tempodlg::Choice::estimated: finish (estimate.beats); return;
            case tempodlg::Choice::project: finish (tempodlg::beatsAt (seconds, request.projectBpm)); return;
            case tempodlg::Choice::noTempo: finish (0.0); return;
            case tempodlg::Choice::range:
            {
                const auto sample = request.sample;
                if (sample == nullptr)
                    return;
                tempodetect::Options options;
                options.minBpm = b.low;
                options.maxBpm = b.high;
                // (round 190wr: on a worker behind a progress window with Cancel)
                auto found = std::make_shared<tempodetect::Result>();
                juce::Component::SafePointer<TempoDetectionPanel> safe (this);
                runSmartJob (tr ("Tempo detection"), tr ("Detecting the tempo..."),
                             [sample, options, found] (const SmartJobContext&) {
                                 *found = tempodetect::detect (sample->leftData(), sample->isStereo() ? sample->rightData() : nullptr, sample->frames(),
                                                               sample->sampleRate, options);
                             },
                             [safe, found] {
                                 if (safe == nullptr)
                                     return;
                                 if (found->bpm <= 0.0)
                                 {
                                     juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Detect tempo"), tr ("No steady tempo was found in this sample."));
                                     return;
                                 }
                                 safe->finish (found->beats);
                             });
                return;
            }
            case tempodlg::Choice::typeBpm:
            case tempodlg::Choice::typeBeats:
            {
                const auto bpm = b.choice == tempodlg::Choice::typeBpm;
                auto* window = new juce::AlertWindow (bpm ? tr ("Type in (BPM)") : tr ("Type in (beats)"), bpm ? tr ("Tempo (BPM)") : tr ("Length (beats)"),
                                                      juce::MessageBoxIconType::NoIcon, this);
                const auto now = bpm ? (estimate.bpm > 0.0 ? estimate.bpm : request.projectBpm) : tempodlg::beatsAt (seconds, estimate.bpm > 0.0 ? estimate.bpm : request.projectBpm);
                window->addTextEditor ("value", juce::String (tempodlg::bpmText (now)));
                window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
                window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
                window->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<TempoDetectionPanel> (this), window, bpm] (int result) {
                                             if (result != 1 || safe == nullptr)
                                                 return;
                                             const auto v = window->getTextEditorContents ("value").retainCharacters ("0123456789.,").replaceCharacter (',', '.').getDoubleValue();
                                             if (v <= 0.0)
                                                 return;
                                             safe->finish (bpm ? tempodlg::beatsAt (safe->seconds, v) : v);
                                         }),
                                         true);
                return;
            }
        }
    }

    TempoDetectionRequest request;
    tempodetect::Result estimate;
    double seconds = 0.0;
    juce::TextEditor text;
    juce::OwnedArray<juce::TextButton> buttons;
    std::vector<tempodlg::Button> choices;
    juce::Rectangle<int> panel;
    static constexpr int panelHeight = 300; // (FL's text panel)
};
} // namespace

juce::String tempoDetectionTitle (const juce::String& name)
{
    return tr ("Tempo detection") + " - " + name;
}

std::unique_ptr<juce::Component> makeTempoDetectionPanel (TempoDetectionRequest request)
{
    return std::make_unique<TempoDetectionPanel> (std::move (request));
}

juce::String pressTempoDetectionButton (juce::Component& panel, int index)
{
    auto* p = dynamic_cast<TempoDetectionPanel*> (&panel);
    return p != nullptr ? p->press (index) : juce::String();
}

void showTempoDetectionDialog (TempoDetectionRequest request)
{
    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = tempoDetectionTitle (request.name);
    o.content.setOwned (makeTempoDetectionPanel (std::move (request)).release());
    o.dialogBackgroundColour = theme::colour::bg2;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = false;
    if (auto* w = windowhints::launchAsync (o))
        keepAboveMainWindow (*w);
}
} // namespace lynx::ui
