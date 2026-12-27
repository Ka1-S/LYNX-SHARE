#include "core/ChoiceText.h" // round 190zz (item 1e on the generator pages)
#include "ui/BaseDiag.h"
#include "ui/I18nEntry.h"
#include <unordered_map>
#include <optional>
#include "engine/SafeText.h"
#include "ui/AccessibilityLynx.h"
#include "ui/OpenLink.h" // round 190xr: links in offline mode
#include "ui/KeyText.h" // round 190uv (issue #393)
#include "engine/SafeWrite.h"
#include "ui/WindowHints.h"
#include "ui/ModRing.h"
#include "ui/DemoMode.h" // round 190pl
#include "ui/WindowOwner.h"
#include "core/NoteNames.h"
#include "ui/ChannelSettings.h"
#include "core/EditorScale.h"
#include "core/FlControlMenus.h"
#include "core/FlVoiceBlock.h"
#include "core/FlmDwSampler.h"
#include "core/SamplerPage.h"
#include "ui/NewtoneEditor.h"
#include "ui/EditorTools.h"
#include "ui/FileChoosers.h"
#include "ui/Icons.h"
#include "ui/WrapperMenu.h"
#include "ui/RemoteControl.h"
#include "core/SlicexInstrument.h"
#include "ui/LayerEditor.h"
#include "ui/DanceView.h"
#include "ui/Controllers164.h"
#include "ui/VoltageEditor.h"
#include "ui/AutomationUi.h"
#include "ui/BrowserComponent.h"

#include "core/MixerOps.h"
#include "ui/PluginHeader.h"
#include "core/ClipOps.h"
#include "core/TempoDetect.h"
#include "ui/AudioClipboard.h"
#include "ui/AudioEditor.h"
#include "ui/TempoDetectionDialog.h"

#include <cstring>
#include <functional>

#include "core/DrumSynthLive.h"
#include "core/FlSynths.h"
#include "core/FlKeys.h"
#include "core/ChannelMiscFx.h"
#include "core/FlpImport.h"
#include "core/Harmor.h"
#include "core/HarmorControls.h"
#include "core/Gms.h"
#include "core/MiniSynth.h"
#include "core/SimSynth.h"
#include "core/Drumaxx.h"
#include "core/DrumControls.h"
#include <map>
#include "core/Granulizer.h"
#include "core/Morphine.h"
#include "core/Ogun.h"
#include "core/Dx10.h"
#include "core/Kepler.h"
#include "core/PoiZone.h"
#include "core/LynxBanks.h"
#include "core/ModelParams.h"
#include "core/SynthParams.h"
#include "core/BassDrum.h"
#include "core/FruitKick.h"
#include "core/LynxDrums.h"
#include "core/ActivityLight.h"
#include "core/Toxic.h"
#include "core/ThreeOsc.h"
#include "core/BeepMap.h"
#include "core/Sawer.h"
#include "core/TransistorBass.h"
#include "core/Slayer.h"
#include "core/SytrusEngine.h"
#include "core/SynthPresets.h"
#include "core/PluginLayout.h"
#include "engine/SampleLibrary.h"
#include "engine/Text.h"
#include "core/RackOps.h"
#include "core/NativeData.h"
#include "core/NativeEngines.h"
#include "core/PresetCycle.h"
#include "core/GeneratorPresets.h"
#include "core/PluginHelp.h"
#include "ui/WindowPlaces.h"
#include "ui/GeneratorPresetMenu.h"
#include "ui/ControllerEditors.h"
#include "ui/HintBar.h"
#include "ui/MidiClipboard.h"
#include "ui/PianoRollComponent.h"
#include "engine/MidiFileIo.h"
#include "ui/ValueControl.h"
#include "ui/I18n.h"
#include "ui/Motion.h"
#include "ui/PluginSkin.h"
#include "ui/ImageReadback.h" // (round 190zy-A: the base picture)
#include "ui/PaintAB.h"
#include "ui/Theme.h"
#include "ui/TextCache.h"
#include "ui/CaptionRoom.h" // round 190zp-a
#include "core/TextFit.h"
#include "ui/WaveformView.h"
#include "ui/SoundFontEditor.h"
#include "ui/VfxEditors.h"
#include "ui/VideoPlayerView.h"
#include "ui/WaveTravellerEditor.h"
#include "ui/DirectWaveEditor.h"
#include "ui/FpcEditor.h"
#include "ui/TetraEditor.h"
#include "ui/LynxModelEditor.h"
#include "ui/HelixEditor.h"
#include "ui/BraidMatrix.h"
#include "core/Braid.h"
#include "core/PocketSuperSaw.h"
#include "ui/ValueControl.h" // (round 190zv-C1: ui::isResetClick on the SuperSaw page)
#include <limits>
#include <set>
#include "ui/FruitySlicerEditor.h"
#include "ui/FlVoicePanel.h"
#include "core/FruitySlicer.h"
#include "ui/SlicexEditor.h"
#include "platform/FileTypes.h"
#include "ui/BrowserComponent.h"
#include "engine/SampleLibrary.h"
#include "core/SampleFiles.h"
#include "core/ProjectContents.h"
#include "core/VelocityFx.h" // round 191k-7

namespace lynx
{
namespace
{
// Which channel a page edits (round 164f): a Channel Rack channel, or the generator of a Patcher node found through
// `locate` (index −1) — the same pages edit both, so a node opens the editor its engine has on a channel.
struct ChannelRef
{
    std::function<ChannelDef* (Song&)> locate;
    int index = -1; // the Channel Rack index (automation targets, its windows); −1 = a Patcher node

    static ChannelRef rack (int c)
    {
        return { [c] (Song& s) -> ChannelDef* { return c >= 0 && c < (int) s.channels.size() ? &s.channels[(std::size_t) c] : nullptr; }, c };
    }
    const ChannelDef* get (const AudioEngine& engine) const { return locate ? cowRead ([&] { return locate (const_cast<Song&> (engine.getSong())); }) : nullptr; }
    void edit (AudioEngine& engine, std::function<void (ChannelDef&)> change, bool undoable = true) const
    {
        engine.editSong ([l = locate, change = std::move (change)] (Song& s) {
            if (auto* d = l ? l (s) : nullptr)
                change (*d);
        }, undoable);
    }
};

void showModulationFor (juce::Component& from, AudioEngine& engine, int channel);

// Cutoff and pitch envelopes (FL's channel envelopes), used by the synth and the sampler.
class ModEnvelopeEditor final : public juce::Component
{
public:
    std::function<void()> onChange;
    static constexpr int preferredHeight = 16 + 2 * 62;

    ModEnvelopeEditor()
    {
        const juce::String titles[] = { tr ("Cutoff env."), tr ("Pitch env.") };

        for (int e = 0; e < 2; ++e)
        {
            auto& row = rows[(std::size_t) e];
            row.title.setText (titles[e], juce::dontSendNotification);
            row.title.setFont (theme::font (theme::type::small));
            row.title.getProperties().set ("lynxFitFloor", 8.0f); // (round 190zg: fr "LFO de volume", de "Lautstärke-LFO" whole)
            addAndMakeVisible (row.title);
            knob (row.amount, e == 0 ? -10.0 : -48.0, e == 0 ? 10.0 : 48.0, 0.01, e == 0 ? " oct" : " st");
            row.amount.setDoubleClickReturnValue (true, 0.0);
            row.amount.setTooltip (tr ("0 = off"));

            for (auto* s : { &row.attack, &row.hold, &row.decay, &row.release })
            {
                knob (*s, 0.0, 10.0, 0.001, " s");
                s->setSkewFactorFromMidPoint (0.5);
            }

            knob (row.sustain, 0.0, 1.0, 0.01, "");
        }

        const char* names[] = { TR_NOOP ("Amount"), TR_NOOP ("Attack"), TR_NOOP ("Hold"), TR_NOOP ("Decay"), TR_NOOP ("Sustain"), TR_NOOP ("Release") };

        for (int i = 0; i < 6; ++i)
        {
            labels[(std::size_t) i].setText (tr (names[i]), juce::dontSendNotification);
            labels[(std::size_t) i].setJustificationType (juce::Justification::centred);
            labels[(std::size_t) i].setFont (theme::font (theme::type::caption));
            addAndMakeVisible (labels[(std::size_t) i]);
        }
    }

    void resized() override
    {
        auto area = getLocalBounds();
        auto header = area.removeFromTop (16);
        header.removeFromLeft (80);
        const auto w = header.getWidth() / 6;

        for (auto& l : labels)
            l.setBounds (header.removeFromLeft (w));

        const auto rowH = area.getHeight() / 2;

        for (auto& row : rows)
        {
            auto line = area.removeFromTop (rowH);
            row.title.setBounds (line.removeFromLeft (80).withSizeKeepingCentre (80, 24));
            for (auto* s : { &row.amount, &row.attack, &row.hold, &row.decay, &row.sustain, &row.release })
                s->setBounds (line.removeFromLeft (w));
        }
    }

    void show (const ModEnvelope& filter, const ModEnvelope& pitch)
    {
        rows[0].show (filter);
        rows[1].show (pitch);
    }

    ModEnvelope filter() const { return rows[0].read(); }
    ModEnvelope pitch() const { return rows[1].read(); }

private:
    struct Row
    {
        juce::Label title;
        juce::Slider amount, attack, hold, decay, sustain, release;

        void show (const ModEnvelope& e)
        {
            amount.setValue (e.amount, juce::dontSendNotification);
            attack.setValue (e.attack, juce::dontSendNotification);
            hold.setValue (e.hold, juce::dontSendNotification);
            decay.setValue (e.decay, juce::dontSendNotification);
            sustain.setValue (e.sustain, juce::dontSendNotification);
            release.setValue (e.release, juce::dontSendNotification);
        }

        ModEnvelope read() const
        {
            return { (float) amount.getValue(), (float) attack.getValue(), (float) hold.getValue(),
                     (float) decay.getValue(), (float) sustain.getValue(), (float) release.getValue() };
        }
    };

    void knob (juce::Slider& s, double lo, double hi, double step, const char* suffix)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 16);
        // round 170j: the plugin kit's knobs in LYNX Synth's own art ("the LYNX lab"), or the forced plugin style
        s.getProperties().set (skin::sliderProperty, (juce::int64) skin::artAccent (skin::Art::lynxSynth).getARGB());
        s.getProperties().set (skin::styleProperty, skin::packStyle (skin::Style::themed, skin::Art::lynxSynth));
        s.setRange (lo, hi, step);
        s.setTextValueSuffix (suffix);
        s.onValueChange = [this] {
            if (onChange)
                onChange();
        };
        addAndMakeVisible (s);
    }

    std::array<Row, 2> rows;
    std::array<juce::Label, 6> labels;
};

// Channel LFOs (pan, volume, cutoff, pitch), like FL's.
class LfoEditor final : public juce::Component
{
public:
    std::function<void()> onChange;
    static constexpr int preferredHeight = 18 + lfoTargets * 60;

    LfoEditor()
    {
        const juce::String titles[] = { tr ("Pan LFO"), tr ("Volume LFO"), tr ("Cutoff LFO"), tr ("Pitch LFO") };
        const double amountRange[] = { 1.0, 1.0, 8.0, 24.0 };
        const char* amountSuffix[] = { "", "", " oct", " st" };

        for (int i = 0; i < lfoTargets; ++i)
        {
            auto& row = rows[(std::size_t) i];
            row.title.setText (titles[i], juce::dontSendNotification);
            row.title.setFont (theme::font (theme::type::small));
            row.title.getProperties().set ("lynxFitFloor", 8.0f); // (round 190zg: fr "LFO de volume", de "Lautstärke-LFO" whole)
            addAndMakeVisible (row.title);
            knob (row.amount, -amountRange[i], amountRange[i], 0.01, amountSuffix[i]);
            row.amount.setDoubleClickReturnValue (true, 0.0);
            row.amount.setTooltip (tr ("0 = off"));
            knob (row.period, 0.01, 16.0, 0.001, "");
            row.period.setSkewFactorFromMidPoint (0.5);
            knob (row.delay, 0.0, 8.0, 0.001, "");
            row.delay.setSkewFactorFromMidPoint (0.5);
            knob (row.attack, 0.0, 8.0, 0.001, "");
            row.attack.setSkewFactorFromMidPoint (0.5);
            row.shape.addItemList ({ tr ("Sine"), tr ("Triangle"), tr ("Pulse") }, 1);
            row.shape.onChange = [this] { changed(); };
            addAndMakeVisible (row.shape);
            row.sync.setButtonText (tr ("Beats"));
            row.sync.setTooltip (tr ("Period, delay and fade-in in beats (follows the BPM) instead of seconds"));
            row.sync.onClick = [this] { changed(); };
            addAndMakeVisible (row.sync);
            row.global.setButtonText (tr ("Global"));
            row.global.setTooltip (tr ("Phase follows the song position instead of restarting on each note"));
            row.global.onClick = [this] { changed(); };
            addAndMakeVisible (row.global);
        }

        const juce::String headers[] = { tr ("Amount"), tr ("Period"), tr ("Shape"), tr ("Delay"), tr ("Fade-in"), tr ("Unit") };

        for (int i = 0; i < 6; ++i)
        {
            labels[(std::size_t) i].setText (headers[i], juce::dontSendNotification);
            labels[(std::size_t) i].setJustificationType (juce::Justification::centred);
            labels[(std::size_t) i].setFont (theme::font (theme::type::caption));
            addAndMakeVisible (labels[(std::size_t) i]);
        }
    }

    void resized() override
    {
        auto area = getLocalBounds();
        auto header = area.removeFromTop (18);
        header.removeFromLeft (80);
        const auto w = header.getWidth() / 6;

        for (auto& l : labels)
            l.setBounds (header.removeFromLeft (w));

        const auto rowH = area.getHeight() / lfoTargets;

        for (auto& row : rows)
        {
            auto line = area.removeFromTop (rowH);
            row.title.setBounds (line.removeFromLeft (80).withSizeKeepingCentre (80, 24));
            row.amount.setBounds (line.removeFromLeft (w));
            row.period.setBounds (line.removeFromLeft (w));
            row.shape.setBounds (line.removeFromLeft (w).withSizeKeepingCentre (w - 6, 24));
            row.delay.setBounds (line.removeFromLeft (w));
            row.attack.setBounds (line.removeFromLeft (w));
            auto toggles = line.removeFromLeft (w).withSizeKeepingCentre (w - 6, 50);
            row.sync.setBounds (toggles.removeFromTop (24));
            row.global.setBounds (toggles.removeFromBottom (24));
        }
    }

    void show (const std::array<ChannelLfo, lfoTargets>& lfo)
    {
        for (std::size_t i = 0; i < lfoTargets; ++i)
        {
            auto& row = rows[i];
            const auto& l = lfo[i];
            row.amount.setValue (l.amount, juce::dontSendNotification);
            row.period.setValue (l.period, juce::dontSendNotification);
            row.delay.setValue (l.delay, juce::dontSendNotification);
            row.attack.setValue (l.attack, juce::dontSendNotification);
            row.shape.setSelectedId (l.shape + 1, juce::dontSendNotification);
            row.sync.setToggleState (l.sync, juce::dontSendNotification);
            row.global.setToggleState (l.global, juce::dontSendNotification);
            const auto unit = l.sync ? " t" : " s";
            for (auto* s : { &row.period, &row.delay, &row.attack })
                s->setTextValueSuffix (unit);
        }
    }

    std::array<ChannelLfo, lfoTargets> read() const
    {
        std::array<ChannelLfo, lfoTargets> lfo {};

        for (std::size_t i = 0; i < lfoTargets; ++i)
        {
            const auto& row = rows[i];
            lfo[i] = { (float) row.amount.getValue(), (float) row.period.getValue(), row.sync.getToggleState(),
                       juce::jlimit (0, 2, row.shape.getSelectedId() - 1), (float) row.delay.getValue(), (float) row.attack.getValue(),
                       row.global.getToggleState() };
        }

        return lfo;
    }

private:
    struct Row
    {
        juce::Label title;
        juce::Slider amount, period, delay, attack;
        juce::ComboBox shape;
        juce::ToggleButton sync, global;
    };

    void knob (juce::Slider& s, double lo, double hi, double step, const char* suffix)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 16);
        // round 170j: the plugin kit's knobs in LYNX Synth's own art ("the LYNX lab"), or the forced plugin style
        s.getProperties().set (skin::sliderProperty, (juce::int64) skin::artAccent (skin::Art::lynxSynth).getARGB());
        s.getProperties().set (skin::styleProperty, skin::packStyle (skin::Style::themed, skin::Art::lynxSynth));
        s.setRange (lo, hi, step);
        s.setTextValueSuffix (suffix);
        s.onValueChange = [this] { changed(); };
        addAndMakeVisible (s);
    }

    void changed()
    {
        if (onChange)
            onChange();
    }

    std::array<Row, lfoTargets> rows;
    std::array<juce::Label, 6> labels;
};

// Channel modulation window: cutoff/pitch envelopes and LFOs of the synth or the sampler.
class ModulationPanel final : public juce::Component,
                              private juce::ChangeListener
{
public:
    ModulationPanel (AudioEngine& e, ChannelRef c)
        : engine (e),
          ref (std::move (c))
    {
        envelopes.onChange = [this] { apply(); };
        lfos.onChange = [this] { apply(); };
        addAndMakeVisible (envelopes);
        addAndMakeVisible (lfos);
        // round 191v: a Sampler that runs FL's voice (its Envelope / instrument tab) plays FL's envelopes and LFOs, not these
        flNote.setText (tr ("This channel plays the envelopes and LFOs of its Envelope / instrument tab (FL's); these apply again "
                            "once its envelope or filter is set in LYNX extras."),
                        juce::dontSendNotification);
        flNote.setFont (theme::font (theme::type::small));
        flNote.setColour (juce::Label::textColourId, theme::colour::warning);
        flNote.setJustificationType (juce::Justification::centredLeft);
        addChildComponent (flNote);
        refresh();
        engine.addChangeListener (this);
        setSize (698, 488); // the same page size as the Sample and Misc tabs (the editors share the extra room)
    }

    ~ModulationPanel() override { engine.removeChangeListener (this); }

    void resized() override
    {
        auto area = getLocalBounds().withTrimmedLeft (24).reduced (0, 10);
        if (flNote.isVisible())
            flNote.setBounds (area.removeFromTop (30).withTrimmedRight (12));
        const auto extra = juce::jmax (0, getHeight() - (ModEnvelopeEditor::preferredHeight + 16 + LfoEditor::preferredHeight));
        const auto envExtra = extra / 4, lfoExtra = extra / 2, gap = 16 + (extra - envExtra - lfoExtra);
        envelopes.setBounds (area.removeFromTop (ModEnvelopeEditor::preferredHeight + envExtra));
        area.removeFromTop (gap);
        lfos.setBounds (area.removeFromTop (LfoEditor::preferredHeight + lfoExtra));
    }

    int getChannel() const noexcept { return ref.index; }

private:
    const ChannelDef* current() const
    {
        return ref.get (engine);
    }

    bool isSynth() const { return current() != nullptr && current()->instrument == InstrumentKind::synth; }

    void refresh()
    {
        const auto* c = current();

        if (c == nullptr)
            return;

        if (isSynth())
        {
            envelopes.show (c->synth.filterEnv, c->synth.pitchEnv);
            lfos.show (c->synth.lfo);
        }
        else
        {
            envelopes.show (c->sampler.filterEnv, c->sampler.pitchEnv);
            lfos.show (c->sampler.lfo);
        }
        if (const auto fl = ! isSynth() && flsamplervoice::has (c->sampler); fl != flNote.isVisible())
        {
            flNote.setVisible (fl);
            resized();
        }

        // only its own window: as a tab of the channel's window it left that window titled "Modulation - ..." while the
        // Sampler page showed (issue #12)
        // (round 190he: the window's content is the scaled holder around this page)
        if (auto* w = findParentComponentOfClass<juce::DocumentWindow>();
            w != nullptr && (w->getContentComponent() == this
                             || (getParentComponent() == w->getContentComponent() && getParentComponent() != nullptr
                                 && (bool) getParentComponent()->getProperties().getWithDefault ("lynxScaledContent", false))))
            w->setName (tr ("Modulation - {0}", { lynx::utf8text::toJuce (c->name) }));
    }

    void apply()
    {
        if (current() == nullptr)
            return;

        const auto filter = envelopes.filter(), pitch = envelopes.pitch();
        const auto lfo = lfos.read();
        const auto synth = isSynth();

        ref.edit (engine, [synth, filter, pitch, lfo] (ChannelDef& channelDef) {
            auto& ch = channelDef;

            if (synth)
            {
                ch.synth.filterEnv = filter;
                ch.synth.pitchEnv = pitch;
                ch.synth.lfo = lfo;
            }
            else
            {
                ch.sampler.filterEnv = filter;
                ch.sampler.pitchEnv = pitch;
                ch.sampler.lfo = lfo;
            }
        });
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }

    AudioEngine& engine;
    ChannelRef ref;
    ModEnvelopeEditor envelopes;
    LfoEditor lfos;
    juce::Label flNote;
};

// A Sampler knob: right-click opens its automation menu instead of moving it (issue #12)
class MenuSlider final : public juce::Slider
{
public:
    std::function<void()> onMenu;

    void mouseDown (const juce::MouseEvent& e) override
    {
        menuClick = e.mods.isPopupMenu() && onMenu != nullptr;
        if (menuClick)
            onMenu();
        else
            juce::Slider::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! menuClick)
            juce::Slider::mouseDrag (e);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! menuClick)
            juce::Slider::mouseUp (e);
        menuClick = false;
    }

private:
    bool menuClick = false;
};

#include "ui/PocketSuperSawPage.inc" // round 190zv-C1: FL Studio Mobile's SuperSaw page (sawpage::Page)

// Physical-model channels (Sakura, Drumpad; REA_rodada28): knobs for the main raw FL parameters (0..1)
// Round 190zz (item 1e, after sub-round A's core/ChoiceText.h): a generator page's choice as the effect editors show it,
// the same text on the menu button, its list, the tabs and the radios: "@<parameter>: <choice>", else its place in the
// list's translation, else the word alone
static juce::String choiceShown190zz (const plugui::LayoutItem& item, const std::vector<std::string>& labels, int o)
{
    if (o < 0 || o >= (int) labels.size())
        return {};
    const auto find = [] (const std::string& key) -> std::optional<std::string> {
        // (as the effect editors' tableText: an entry that keeps the English text counts, ui/I18nEntry.h)
        if (const auto t = lynx::trEntry (lynx::utf8text::toJuce (key)))
            return t->toStdString();
        return std::nullopt;
    };
    return lynx::utf8text::toJuce (lynx::choicetext::shown (find, item.param != nullptr ? item.param : "", item.options != nullptr ? item.options : "",
                                                            labels, (std::size_t) o));
}

class ModelPanel final : public juce::Component,
                         public juce::TooltipClient,
                         public demo::ParamSource,
                         public juce::DragAndDropTarget,
                         public juce::FileDragAndDropTarget,
                         private juce::ChangeListener,
                         private juce::Timer
{
public:
    ModelPanel (AudioEngine& e, ChannelRef c)
        : engine (e),
          ref (std::move (c))
    {
        static const ChannelDef none;
        const auto* found = ref.get (engine);
        const auto& def = found != nullptr ? *found : none;
        sakura = def.instrument == InstrumentKind::sakura;
        boobass = def.instrument == InstrumentKind::boobass;
        drumsynth = def.instrument == InstrumentKind::drumsynth;
        harmless = def.instrument == InstrumentKind::harmless;
        harmor = def.instrument == InstrumentKind::harmor;
        gms = def.instrument == InstrumentKind::gms;
        morphine = def.instrument == InstrumentKind::morphine;
        autogun = def.instrument == InstrumentKind::autogun;
        transistorBass = def.instrument == InstrumentKind::transistorbass;
        transistorBassMobile = transistorBass && transistorBassIsFlm (def);
        ogun = def.instrument == InstrumentKind::ogun || autogun; // Autogun: Ogun's parameter layout (REA_rodada57)
        miniSynth = def.instrument == InstrumentKind::minisynth;
        dx10 = def.instrument == InstrumentKind::dx10;
        kepler = def.instrument == InstrumentKind::kepler;
        keplerExo = def.instrument == InstrumentKind::keplerExo;
        poizone = def.instrument == InstrumentKind::poizone;
        fruitkick = def.instrument == InstrumentKind::fruitkick;
        bassdrum = def.instrument == InstrumentKind::bassdrum;
        toxic = def.instrument == InstrumentKind::toxic;
        threeOsc = def.instrument == InstrumentKind::threeosc;
        simSynth = def.instrument == InstrumentKind::simsynth;
        wasp = def.instrument == InstrumentKind::wasp;
        plucked = def.instrument == InstrumentKind::plucked;
        beepMap = def.instrument == InstrumentKind::beepmap;
        sawer = def.instrument == InstrumentKind::sawer;
        flKeys = def.instrument == InstrumentKind::flkeys;
        granulizer = def.instrument == InstrumentKind::granulizer;
        drumaxx = def.instrument == InstrumentKind::drumaxx;
        slayer = def.instrument == InstrumentKind::slayer;
        fruityDance = def.instrument == InstrumentKind::fruitydance;
        pocketSuperSaw = def.instrument == InstrumentKind::pocketSuperSaw; // round 190by
        braid = def.instrument == InstrumentKind::braid; // round 190yz (A-Braid 99d88b): its own header line and Meld's value text
        lynxDrum = lynxdrums::isDrum (def.instrument); // round 190sy: LYNX's Kick, Snare, Clap and Hat
        // round 168q: the engines that run FL's own files say so when this computer lacks them
        engineFilesMissing = false;
        dataSource = natives::dataSource (def); // round 190rh: LYNX's own data set in place of FL's says so too
        engineFilesMissing = engineFilesMissing || dataSource == natives::DataSource::missing || dataSource == natives::DataSource::ownForFl;
        sytrus = def.instrument == InstrumentKind::sytrus;
        // DrumSynth Live: the patch on the key selected in FL's editor (raw FL values)
        if (drumsynth)
        {
            if (lynx::drumSynthEditorKeyIndex < (int) def.modelParams.size())
                editorKey = (int) def.modelParams[(std::size_t) lynx::drumSynthEditorKeyIndex];
            if (drumSynthKeyToSlot (editorKey) < 0)
                editorKey = 60;
            wavesFound = ! def.samplePath.empty();
        }
        const auto offset = drumsynth ? drumSynthPatchParams * drumSynthKeyToSlot (editorKey) : 0;
        static const std::pair<int, const char*> sakuraKnobs[] = {
            { 0, "Master" }, { 1, "Tune" }, { 2, "Attack" }, { 3, "Decay" }, { 4, "Sustain" }, { 5, "Release" },
            { 6, "Str1 decay" }, { 9, "Str1 damp" }, { 11, "Str2 decay" }, { 14, "Str2 damp" }, { 16, "Saturation" },
            { 17, "String mix" }, { 18, "Stereo sep" }, { 19, "Comb ratio" }, { 22, "Comb level" }, { 24, "Lo-cut" },
            { 29, "Hi-cut" }, { 30, "Hi-cut res" }, { 31, "Noise level" }, { 32, "Noise rate" } };
        static const std::pair<int, const char*> drumpadKnobs[] = {
            { 2, "Mallet amp" }, { 3, "Mallet decay" }, { 4, "Mallet noise" }, { 6, "Decay" }, { 7, "Cutoff" },
            { 8, "Tension" }, { 9, "Phase" }, { 10, "Material" }, { 11, "Size" }, { 12, "Shape" }, { 13, "Low freq" },
            { 18, "Mid freq" }, { 19, "Mid level" }, { 24, "High freq" }, { 25, "High level" }, { 27, "Lo-fi" },
            { 28, "Hold" }, { 29, "Pitch" } };
        auto add = [&] (int index, const char* name, double low = 0.0, double high = -1.0) {
            auto knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
            index += offset;
            if (high > low)
                knob->setRange (low, high, 1.0);
            else
                knob->setRange (0.0, boobass ? 65535.0 : 1.0, boobass ? 1.0 : 0.001);
            knob->setValue (index < (int) def.modelParams.size() ? def.modelParams[(std::size_t) index] : 0.0, juce::dontSendNotification);
            knob->setName (name);
            knob->onValueChange = [this, index, k = knob.get()] {
                ref.edit (engine, [index, v = (float) k->getValue()] (ChannelDef& channelDef) {
                    auto& params = channelDef.modelParams;
                    if (index < (int) params.size())
                        params[(std::size_t) index] = v;
                });
            };
            addAndMakeVisible (*knob);
            knobs.push_back (std::move (knob));
        };
        static const std::pair<int, const char*> booBassKnobs[] = { { 0, "Bass" }, { 1, "Mid" }, { 2, "Treble" } };
        struct Ranged { int index; const char* name; double low, high; };
        static const Ranged drumSynthKnobs[] = {
            { 0, "Level", 0, 128 }, { 1, "Pan", -64, 64 }, { 2, "Tone", -50, 50 }, { 3, "Harmonics", -50, 50 },
            { 4, "Osc1 freq", 0, 1000 }, { 7, "Osc1 decay", 0, 127 }, { 8, "Osc1 level", 0, 127 }, { 10, "Osc2 freq", 0, 1000 },
            { 13, "Osc2 decay", 0, 127 }, { 14, "Osc2 level", 0, 127 }, { 17, "Wave mix", 0, 127 }, { 21, "Release", 0, 127 },
            { 23, "Click", 0, 100 }, { 33, "Ring mod", 0, 127 } };
        // Harmless: raw FL values (REA_rodada21/32 ranges)
        static const Ranged harmlessKnobs[] = {
            { 36, "Volume", 0, 2000 }, { 26, "Attack", 0, 1000 }, { 27, "Decay", 0, 1000 }, { 28, "Release", 0, 1000 },
            { 54, "Cutoff", 0, 8192 }, { 59, "Resonance", 0, 1000 }, { 52, "Filter env", -1000, 1000 },
            { 31, "Pluck", 0, 1000 }, { 23, "Mask mix", 0, 1000 }, { 65, "Unison", 1, 9 }, { 67, "Uni detune", 0, 256 },
            { 25, "Tremolo", 0, 1000 }, { 71, "Phaser mix", 0, 1000 }, { 79, "Harmonizer", 0, 1000 } };
        // Harmor: raw FL integers inside the saved state, both parts and the global strip (core/HarmorControls.h, round 172a)
        auto addHarmor = [&] (int n) {
            const auto& k = harmorui::controls()[(std::size_t) n];
            const auto at = harmorParamOffset (def.pluginState, k.part, k.index);
            if (at < 0)
                return;
            std::int32_t value = 0;
            std::memcpy (&value, def.pluginState.data() + at, 4);
            auto knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
            knob->setRange (k.low, k.high, 1.0);
            knob->setValue (k.invert ? k.low + k.high - value : value, juce::dontSendNotification);
            knob->setName (lynx::utf8text::toJuce (k.name));
            knob->onValueChange = [this, part = k.part, index = k.index, flip = k.invert ? k.low + k.high : 0, s = knob.get()] {
                const auto shown = (std::int32_t) s->getValue();
                editOwn ([part, index, v = flip != 0 ? flip - shown : shown] (ChannelDef& channelDef) {
                    auto& st = channelDef.pluginState;
                    if (const auto o = harmorParamOffset (st, part, index); o >= 0)
                        std::memcpy (st.data() + o, &v, 4);
                });
            };
            stateKnobs.push_back ({ knob.get(), n });
            addAndMakeVisible (*knob);
            knobs.push_back (std::move (knob));
        };
        // GMS / Morphine: the plugin's own 0…1 floats inside the saved state (GMS P[i], Morphine global A[i]; REA_rodada39)
        struct FloatKnob { int index; const char* name; };
        static const FloatKnob gmsKnobs[] = {
            { 0, "Master" }, { 1, "Pan" }, { 8, "Level" }, { 4, "Attack" }, { 5, "Decay" }, { 6, "Sustain" }, { 7, "Release" },
            { 12, "Cutoff" }, { 13, "Resonance" }, { 16, "Env1 amount" }, { 50, "Modulation" }, { 48, "Osc2 mix" }, { 49, "Osc3 mix" },
            { 45, "Noise" }, { 41, "Unison" }, { 42, "Uni detune" }, { 43, "Stereo" }, { 10, "Slide time" } };
        static const FloatKnob morphineKnobs[] = {
            { 0, "Master" }, { 9, "Attack" }, { 10, "Decay" }, { 11, "Sustain" }, { 12, "Release" }, { 1, "Glide" }, { 4, "Vel curve" },
            { 7, "Overdrive" }, { 14, "Chorus mix" }, { 21, "Delay mix" }, { 25, "Reverb mix" }, { 36, "Noise mix" } };
        // BassDrum: its 23 floats 0…1 inside the saved state (REA_rodada15 §12.3 / rodada43 §2.2)
        static const FloatKnob bassDrumKnobs[] = {
            { 0, "Output" }, { 6, "Base" }, { 7, "Peak" }, { 8, "Slide" }, { 2, "Duration" }, { 5, "Attack" }, { 4, "Drive" },
            { 3, "Butt" }, { 15, "Click level" }, { 14, "Click freq" }, { 13, "Click cut" }, { 21, "Noise mix" }, { 22, "Noise filter" },
            { 20, "Noise pitch" }, { 19, "Noise start" }, { 1, "Sampling" } };
        // MiniSynth: its 43 floats 0…1 inside the saved state (REA_rodada41 §1.2)
        static const FloatKnob miniSynthKnobs[] = {
            { 5, "Osc kind" }, { 6, "Osc mod" }, { 7, "Noise" }, { 1, "Transpose" }, { 8, "Cutoff" }, { 9, "Resonance" },
            { 16, "Filter env" }, { 21, "Attack" }, { 22, "Decay" }, { 23, "Sustain" }, { 24, "Release" }, { 20, "LFO amount" },
            { 19, "LFO rate" }, { 2, "Slide time" } };
        auto paramOffset = [this] (const std::vector<std::uint8_t>& st, int index) {
            return gms ? gmsParamOffset (st, index)
                       : miniSynth ? miniSynthParamOffset (st, index)
                       : poizone ? poizoneParamOffset (st, index)
                       : bassdrum ? bassDrumParamOffset (st, index)
                       : toxic ? toxicParamOffset (st, index) : morphineParamOffset (st, index);
        };
        auto addFloat = [&] (const FloatKnob& k) {
            const auto at = paramOffset (def.pluginState, k.index);
            if (at < 0)
                return;
            float value = 0.0f;
            std::memcpy (&value, def.pluginState.data() + at, 4);
            auto knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
            knob->setRange (0.0, 1.0, 0.001);
            knob->setValue (std::isfinite (value) ? std::clamp (value, 0.0f, 1.0f) : 0.0f, juce::dontSendNotification);
            knob->setName (k.name);
            knob->onValueChange = [this, k, paramOffset, s = knob.get()] {
                ref.edit (engine, [k, paramOffset, v = (float) s->getValue()] (ChannelDef& channelDef) {
                    auto& st = channelDef.pluginState;
                    if (const auto o = paramOffset (st, k.index); o >= 0)
                        std::memcpy (st.data() + o, &v, 4);
                });
            };
            addAndMakeVisible (*knob);
            knobs.push_back (std::move (knob));
        };
        // SimSynth: its 45 doubles 0…1 at the start of the saved state (REA_rodada64 §1.1)
        static const FloatKnob simSynthKnobs[] = {
            { 3, "Osc 1 level" }, { 10, "Osc 2 level" }, { 17, "Osc 3 level" }, { 26, "Cutoff" }, { 27, "Resonance" },
            { 28, "Filter env" }, { 30, "Key track" }, { 35, "Attack" }, { 36, "Decay" }, { 37, "Sustain" }, { 38, "Release" },
            { 22, "LFO rate" }, { 29, "LFO cutoff" }, { 39, "Volume" } };
        auto addDouble = [&] (const FloatKnob& k) {
            const auto at = 8 * (std::size_t) k.index;
            if (! simSynthStateUsable (def.pluginState))
                return;
            double value = 0.0;
            std::memcpy (&value, def.pluginState.data() + at, 8);
            auto knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
            knob->setRange (0.0, 1.0, 0.001);
            knob->setValue (std::isfinite (value) ? std::clamp (value, 0.0, 1.0) : 0.0, juce::dontSendNotification);
            knob->setName (k.name);
            knob->onValueChange = [this, at, s = knob.get()] {
                ref.edit (engine, [at, v = s->getValue()] (ChannelDef& channelDef) {
                    auto& st = channelDef.pluginState;
                    if (simSynthStateUsable (st))
                        std::memcpy (st.data() + at, &v, 8);
                });
            };
            addAndMakeVisible (*knob);
            knobs.push_back (std::move (knob));
        };
        // FL Slayer: the 28 parameter integers of the saved state (REA_rodada68 §6.1), ranges of the plugin's controls
        static const Ranged slayerKnobs[] = {
            { 0, "Strings", 0, 6 }, { 1, "Coils", 0, 2 }, { 2, "Pickup", 0, 65535 }, { 3, "Tone", 0, 65535 }, { 4, "Slap", 0, 65535 },
            { 5, "Fret", 0, 65535 }, { 6, "Harmonic", 0, 65535 }, { 7, "Damp", 0, 65535 }, { 8, "Vel volume", 0, 65535 },
            { 9, "Vel damp", 0, 65535 }, { 12, "Amp type", 0, 3 }, { 13, "Drive", 0, 65535 }, { 14, "Presence", 0, 65535 },
            { 15, "Feedback", 0, 65535 }, { 16, "EQ low", 0, 65535 }, { 17, "EQ mid", 0, 65535 }, { 18, "EQ high", 0, 65535 },
            { 19, "Cabinet", 0, 3 }, { 20, "Effect", 0, 15 }, { 21, "FX par 1", 0, 65535 }, { 22, "FX par 2", 0, 65535 },
            { 24, "Mode", 0, 5 }, { 25, "Timing", 0, 65535 }, { 26, "Latch", 0, 1 }, { 27, "Glissando", 0, 1 } };
        auto addSlayer = [&] (const Ranged& k) {
            const auto at = 4 + 4 * (std::size_t) k.index;
            if (! slayerStateUsable (def.pluginState) || at + 4 > def.pluginState.size())
                return;
            std::int32_t value = 0;
            std::memcpy (&value, def.pluginState.data() + at, 4);
            auto knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
            knob->setRange ((double) k.low, (double) k.high, 1.0);
            knob->setValue ((double) std::clamp ((int) value, (int) k.low, (int) k.high), juce::dontSendNotification);
            knob->setName (k.name);
            knob->onValueChange = [this, at, s = knob.get()] {
                ref.edit (engine, [at, v = (std::int32_t) s->getValue()] (ChannelDef& channelDef) {
                    auto& st = channelDef.pluginState;
                    if (slayerStateUsable (st) && at + 4 <= st.size())
                        std::memcpy (st.data() + at, &v, 4);
                });
            };
            addAndMakeVisible (*knob);
            knobs.push_back (std::move (knob));
        };
        // Sytrus: its "Main settings" page, raw FL integers inside the saved (zlib) state (REA_rodada74 §3)
        auto addSytrus = [&] (int setting) {
            const auto value = sytrus::settingValue (def.pluginState, setting);
            if (! value)
                return;
            const auto& d = sytrus::settings()[(std::size_t) setting];
            auto knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
            knob->setRange (d.low, d.high, 1.0);
            knob->setValue (std::clamp (*value, d.low, d.high), juce::dontSendNotification);
            knob->setName (d.name);
            knob->onValueChange = [this, setting, s = knob.get()] {
                editOwn ([setting, v = (int) s->getValue()] (ChannelDef& channelDef) {
                    sytrus::setSetting (channelDef.pluginState.edit(), setting, v);
                });
            };
            stateKnobs.push_back ({ knob.get(), setting });
            addAndMakeVisible (*knob);
            knobs.push_back (std::move (knob));
        };
        // Ogun: raw FL integers P0…P63 inside the saved (zlib) state (REA_rodada37 §1.3)
        static const Ranged ogunKnobs[] = {
            { 0, "Master vol", 0, 256 }, { 5, "Pre-decay", 0, 1000 }, { 6, "Decay", 0, 10000 }, { 7, "Release", 0, 10000 },
            { 8, "Fullness", -1000, 1000 }, { 9, "Morph", 0, 1000 }, { 10, "Seed 1", 0, 1000 }, { 11, "Seed 2", 0, 1000 },
            { 52, "Richness", 6, 16 }, { 12, "Unison", 1, 9 }, { 15, "Uni pitch", 0, 256 }, { 17, "Cutoff", 0, 256 },
            { 18, "Resonance", 0, 256 }, { 3, "Mod X", 0, 512 }, { 4, "Mod Y", 0, 512 }, { 54, "Quality", 0, 4 } };
        static const Ranged autogunKnobs[] = { { 63, "Magic dust", 0, 1000 } };
        auto addOgun = [&] (const Ranged& k) {
            const auto value = ogunParam (def.pluginState, k.index);
            if (! value)
                return;
            auto knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
            knob->setRange (k.low, k.high, 1.0);
            knob->setValue (*value, juce::dontSendNotification);
            knob->setName (k.name);
            knob->onValueChange = [this, index = k.index, s = knob.get()] {
                ref.edit (engine, [index, v = (int) s->getValue()] (ChannelDef& channelDef) {
                    ogunSetParam (channelDef.pluginState.edit(), index, v);
                });
            };
            addAndMakeVisible (*knob);
            knobs.push_back (std::move (knob));
        };
        // Fruit Kick: its six integers (REA_rodada10 §4.2 ranges)
        static const Ranged fruitKickKnobs[] = {
            { 0, "Max freq", -2400, 3600 }, { 1, "Min freq", -1200, 1200 }, { 2, "Freq decay", 0, 256 }, { 3, "Amp decay", 0, 256 },
            { 4, "Click", 0, 64 }, { 5, "Distortion", 0, 128 } };
        auto addFruitKick = [&] (const Ranged& k) {
            auto knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
            knob->setRange (k.low, k.high, 1.0);
            knob->setValue (fruitKickParam (def.pluginState, k.index), juce::dontSendNotification);
            knob->setName (k.name);
            knob->onValueChange = [this, index = k.index, s = knob.get()] {
                ref.edit (engine, [index, v = (int) s->getValue()] (ChannelDef& channelDef) {
                    fruitKickSetParam (channelDef.pluginState.edit(), index, v);
                });
            };
            addAndMakeVisible (*knob);
            knobs.push_back (std::move (knob));
        };
        // Fruity DX10: the 22 raw FL integers of the saved state (REA_rodada42 §1.2)
        static const Ranged dx10Knobs[] = {
            { 0, "Attack", 0, 65536 }, { 1, "Decay", 0, 65536 }, { 2, "Release", 0, 65536 }, { 21, "Coarse", -3, 3 },
            { 11, "Waveform", 0, 65536 }, { 10, "Vibrato", 0, 65536 }, { 13, "LFO rate", 0, 65536 },
            { 3, "Mod 1 coarse", 0, 65536 }, { 4, "Mod 1 fine", 0, 65536 }, { 5, "Mod 1 init", 0, 65536 }, { 6, "Mod 1 time", 0, 65536 },
            { 7, "Mod 1 sustain", 0, 65536 }, { 8, "Mod 1 release", 0, 65536 }, { 9, "Mod 1 velocity", 0, 65536 },
            { 14, "Mod 2 coarse", 0, 65536 }, { 15, "Mod 2 fine", 0, 65536 }, { 16, "Mod 2 init", 0, 65536 }, { 17, "Mod 2 time", 0, 65536 },
            { 18, "Mod 2 sustain", 0, 65536 }, { 19, "Mod 2 release", 0, 65536 }, { 20, "Mod 2 velocity", 0, 65536 }, { 12, "Mod thru", 0, 65536 } };
        auto addDx10 = [&] (const Ranged& k) {
            const auto value = dx10Param (def.pluginState, k.index);
            if (! value)
                return;
            auto knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
            knob->setRange (k.low, k.high, 1.0);
            knob->setValue (*value, juce::dontSendNotification);
            knob->setName (k.name);
            knob->onValueChange = [this, index = k.index, s = knob.get()] {
                ref.edit (engine, [index, v = (int) s->getValue()] (ChannelDef& channelDef) {
                    dx10SetParam (channelDef.pluginState.edit(), index, v);
                });
            };
            addAndMakeVisible (*knob);
            knobs.push_back (std::move (knob));
        };
        // 3x Osc: the 21 parameters of the saved state, then invert ×3, AM and HQ (REA_rodada47 §1.1)
        static const char* const threeOscNames[] = {
            "Osc 1 pan", "Osc 1 shape", "Osc 1 coarse", "Osc 1 fine", "Osc 1 phase", "Osc 1 detune", "Osc 2 mix", "Osc 2 pan",
            "Osc 2 shape", "Osc 2 coarse", "Osc 2 fine", "Osc 2 phase", "Osc 2 detune", "Osc 3 mix", "Osc 3 pan", "Osc 3 shape",
            "Osc 3 coarse", "Osc 3 fine", "Osc 3 phase", "Osc 3 detune", "Phase rand", "Invert 1", "Invert 2", "Invert 3",
            "Osc 3 AM", "HQ" };
        auto addThreeOsc = [&] (int index) {
            const auto value = threeOscParam (def.pluginState, index);
            if (! value)
                return;
            const auto [low, high] = threeOscParamRange (index);
            auto knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
            knob->setRange (low, high, 1.0);
            knob->setValue (*value, juce::dontSendNotification);
            knob->setName (threeOscNames[index]);
            knob->onValueChange = [this, index, s = knob.get()] {
                editOwn ([index, v = (int) s->getValue()] (ChannelDef& channelDef) {
                    threeOscSetParam (channelDef.pluginState.edit(), index, v);
                });
            };
            stateKnobs.push_back ({ knob.get(), index });
            addAndMakeVisible (*knob);
            knobs.push_back (std::move (knob));
        };
        // Fruity Granulizer: the 12 parameters of the saved state (REA_rodada67 §1)
        static const char* const granulizerNames[] = {
            "Grain attack", "Grain hold", "Grain spacing", "Wave spacing", "Effect depth", "Effect speed", "Randomness",
            "Stereo", "Loop", "Freeze", "Sample start", "Transient hold" };
        auto addGranulizer = [&] (int index) {
            const auto value = granulizerParam (def.pluginState, index);
            if (! value)
                return;
            const auto [low, high] = granulizerParamRange (index);
            auto knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
            knob->setRange (low, high, 1.0);
            knob->setValue (*value, juce::dontSendNotification);
            knob->setName (granulizerNames[index]);
            knob->onValueChange = [this, index, s = knob.get()] {
                ref.edit (engine, [index, v = (int) s->getValue()] (ChannelDef& channelDef) {
                    granulizerSetParam (channelDef.pluginState.edit(), index, v);
                });
            };
            addAndMakeVisible (*knob);
            knobs.push_back (std::move (knob));
        };
        // Drumaxx: the master level and the 16 pad volumes, 0…1 floats of the saved state (REA_rodada67 §6)
        auto addDrumaxx = [&] (int index, const juce::String& name) {
            const auto value = drumaxxParam (def.pluginState, index);
            if (! std::isfinite (value))
                return;
            auto knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
            knob->setRange (0.0, 1.0, 0.001);
            knob->setValue (std::clamp ((double) value, 0.0, 1.0), juce::dontSendNotification);
            knob->setName (name);
            knob->onValueChange = [this, index, s = knob.get()] {
                ref.edit (engine, [index, v = (float) s->getValue()] (ChannelDef& channelDef) {
                    drumaxxSetParam (channelDef.pluginState.edit(), index, v);
                });
            };
            addAndMakeVisible (*knob);
            knobs.push_back (std::move (knob));
        };
        // Kepler: the panel's 0…1 floats inside the saved state ("Kepler-1" order, REA_rodada46 §1.1)
        static const FloatKnob keplerKnobs[] = {
            { 33, "Volume" }, { 19, "Cutoff" }, { 20, "Resonance" }, { 22, "Env amount" }, { 26, "Attack" }, { 27, "Decay" },
            { 28, "Sustain" }, { 29, "Release" }, { 11, "PW" }, { 16, "Sub level" }, { 17, "Noise" }, { 5, "LFO rate" },
            { 10, "Vibrato" }, { 18, "High-pass" }, { 30, "Chorus" } };
        // Kepler Exo: the same layout with the "Kepler-2" parameter list (REA_rodada167d §1)
        static const FloatKnob keplerExoKnobs[] = {
            { 0x48, "Volume" }, { 0x25, "Cutoff" }, { 0x26, "Resonance" }, { 0x2c, "Env amount" }, { 0x3d, "Attack" },
            { 0x3e, "Decay" }, { 0x3f, "Sustain" }, { 0x40, "Release" }, { 0x21, "DCO2 level" }, { 0x0e, "DCO2 detune" },
            { 0x30, "LFO1 rate" }, { 0x36, "LFO2 rate" }, { 0x50, "Portamento" }, { 0x24, "High-pass" }, { 0x87, "Saturation" },
            { 0x70, "Delay amount" }, { 0x73, "Delay feedback" }, { 0x80, "Reverb decay" }, { 0x85, "Reverb wet" },
            { 0x93, "Hyper chorus mix" } };
        auto addKepler = [&] (const FloatKnob& k) {
            const auto at = keplerPanelOffset (def.pluginState, k.index);
            if (at < 0)
                return;
            float value = 0.0f;
            std::memcpy (&value, def.pluginState.data() + at, 4);
            auto knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
            knob->setRange (0.0, 1.0, 0.001);
            knob->setValue (std::isfinite (value) ? std::clamp (value, 0.0f, 1.0f) : 0.0f, juce::dontSendNotification);
            knob->setName (k.name);
            knob->onValueChange = [this, k, s = knob.get()] {
                ref.edit (engine, [k, v = (float) s->getValue()] (ChannelDef& channelDef) {
                    auto& st = channelDef.pluginState;
                    if (const auto o = keplerPanelOffset (st, k.index); o >= 0)
                        std::memcpy (st.data() + o, &v, 4);
                });
            };
            addAndMakeVisible (*knob);
            knobs.push_back (std::move (knob));
        };
        // Plucked!: the five int32 knobs of the saved state (REA_rodada65 §1.1)
        static const Ranged pluckedKnobs[] = { { 0, "Decay", 0, 256 }, { 1, "Color", 0, 128 }, { 2, "Normalize", 0, 1 },
                                               { 3, "Gate", 0, 1 }, { 4, "Widen", 0, 1 } };
        auto addPlucked = [&] (const Ranged& k) {
            if (def.pluginState.size() < 20)
                return;
            std::int32_t value = 0;
            std::memcpy (&value, def.pluginState.data() + 4 * k.index, 4);
            auto knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
            knob->setRange (k.low, k.high, 1.0);
            knob->setValue (std::clamp ((double) value, k.low, k.high), juce::dontSendNotification);
            knob->setName (k.name);
            knob->onValueChange = [this, k, s = knob.get()] {
                ref.edit (engine, [k, v = (std::int32_t) s->getValue()] (ChannelDef& channelDef) {
                    auto& st = channelDef.pluginState;
                    if (st.size() >= 20)
                        std::memcpy (st.data() + 4 * k.index, &v, 4);
                });
            };
            addAndMakeVisible (*knob);
            knobs.push_back (std::move (knob));
        };
        // BeepMap: the int32 settings of the saved state (REA_rodada65 §2.1; Frequency's range not confirmed)
        static const Ranged beepMapKnobs[] = { { 0, "Frequency", 0, 9600 }, { 1, "Length", 0, 4096 }, { 2, "Scale", 0, 2 },
                                               { 3, "Use blue", 0, 1 }, { 4, "Grainy", 0, 1 }, { 5, "Loop", 0, 1 }, { 6, "Widen", 0, 1 } };
        auto addBeepMap = [&] (const Ranged& k) {
            const auto at = beepMapParamOffset (def.pluginState, k.index);
            if (at < 0)
                return;
            std::int32_t value = 0;
            std::memcpy (&value, def.pluginState.data() + at, 4);
            auto knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
            knob->setRange (k.low, k.high, 1.0);
            knob->setValue (std::clamp ((double) value, k.low, k.high), juce::dontSendNotification);
            knob->setName (k.name);
            knob->onValueChange = [this, k, s = knob.get()] {
                ref.edit (engine, [k, v = (std::int32_t) s->getValue()] (ChannelDef& channelDef) {
                    auto& st = channelDef.pluginState;
                    if (const auto o = beepMapParamOffset (st, k.index); o >= 0)
                        std::memcpy (st.data() + o, &v, 4);
                });
            };
            addAndMakeVisible (*knob);
            knobs.push_back (std::move (knob));
        };
        // Sawer: 0…1 floats of the saved state (REA_rodada65 §3.3)
        static const FloatKnob sawerKnobs[] = {
            { 0, "Level" }, { 27, "Cutoff" }, { 28, "Resonance" }, { 36, "EGF amount" }, { 2, "Attack" }, { 3, "Decay" },
            { 4, "Sustain" }, { 5, "Release" }, { 19, "Sub level" }, { 18, "Sub harmonic" }, { 26, "Noise" }, { 14, "Unison" },
            { 15, "Uni detune" }, { 45, "LFO amount" } };
        auto addSawer = [&] (const FloatKnob& k) {
            const auto at = sawerParamOffset (def.pluginState, k.index);
            if (at < 0)
                return;
            float value = 0.0f;
            std::memcpy (&value, def.pluginState.data() + at, 4);
            auto knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
            knob->setRange (0.0, 1.0, 0.001);
            knob->setValue (std::isfinite (value) ? std::clamp (value, 0.0f, 1.0f) : 0.0f, juce::dontSendNotification);
            knob->setName (k.name);
            knob->onValueChange = [this, k, s = knob.get()] {
                ref.edit (engine, [k, v = (float) s->getValue()] (ChannelDef& channelDef) {
                    auto& st = channelDef.pluginState;
                    if (const auto o = sawerParamOffset (st, k.index); o >= 0)
                        std::memcpy (st.data() + o, &v, 4);
                });
            };
            addAndMakeVisible (*knob);
            knobs.push_back (std::move (knob));
        };
        // FL Keys: the 15 int32 knobs of the saved state (REA_rodada69 §8.1)
        auto addFlKeys = [&] (int index) {
            const auto state = flkeys::parseState (def.pluginState);
            if (! state)
                return;
            const auto& r = flkeys::knobRange[index];
            auto knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
            knob->setRange (r.min, r.max, 1.0);
            knob->setValue (std::clamp ((double) state->knobs[(std::size_t) index], (double) r.min, (double) r.max), juce::dontSendNotification);
            knob->setName (r.name);
            knob->onValueChange = [this, index, s = knob.get()] {
                editOwn ([index, v = (int) s->getValue()] (ChannelDef& channelDef) {
                    auto& st = channelDef.pluginState;
                    if (auto parsed = flkeys::parseState (st))
                    {
                        parsed->knobs[(std::size_t) index] = v;
                        st = flkeys::writeState (*parsed);
                    }
                });
            };
            stateKnobs.push_back ({ knob.get(), index });
            addAndMakeVisible (*knob);
            knobs.push_back (std::move (knob));
        };
        // an engine whose parameters are listed (core/ModelParams.h, round 168n): one knob per parameter, automatable
        // (right-click: FL's parameter menu; a move is a tweak)
        instrumentKind = def.instrument;
        modelTable = modelparams::tableOf (def.instrument);
        if (modelTable != nullptr && ! modelparams::rawValue (def, modelTable->params->front().index))
            modelTable = nullptr; // (a state the engine can't read: the plain page)
        if (modelTable != nullptr && (drumaxx || drumsynth))
        {
            // round 168p: Drumaxx's pad voice / DrumSynth Live's patch: one knob per control, editing the selected
            // pad's / key's parameter (the pad buttons / the key display pick the part); the rest as listed
            drumPart = drumsynth ? editorKey : drumaxxPadOf (ref.index);
            for (const auto& c : drumcontrols::controls (def.instrument))
                if (c.perPart)
                    addPartParam (def, c);
                else if (const auto* p = modelparams::find (def.instrument, c.index))
                    addModelParam (def, *p);
        }
        else if (modelTable != nullptr)
        {
            for (const auto& p : *modelTable->params)
                addModelParam (def, p);
            // round 190yv (190y9's follow-up): BooBass's Bass / Mid / Treble now come from its table (FL's parameter menu,
            // automation shown on the knob); their text in percent of the 0…65535 travel, as FL's hint shows them
            // ("Bass: 25%", 190y9 capture b4c)
            if (boobass)
                for (auto& k : knobs)
                {
                    k->textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v / 65535.0 * 100.0)) + "%"; };
                    k->updateText();
                }
            // Toxic Biohazard without the user's DLL: the drawn wave (0) and the sine (1) only — the built-in waves
            // 2…32 are FL's files
            if (toxic && ! toxicDllUsable (def.samplePath) && dataSource != natives::DataSource::own && dataSource != natives::DataSource::ownForFl)
                for (auto& k : knobs)
                    if (k->getName().endsWith (" wave"))
                        k->setRange (0.0, 1.0, 1.0);
        }
        else if (flKeys)
            for (int i = 0; i < 15; ++i)
                addFlKeys (i);
        else if (plucked)
            for (const auto& k : pluckedKnobs)
                addPlucked (k);
        else if (beepMap)
            for (const auto& k : beepMapKnobs)
                addBeepMap (k);
        else if (sawer)
            for (const auto& k : sawerKnobs)
                addSawer (k);
        else if (threeOsc)
            for (int i = 0; i < threeOscParamCount(); ++i)
                addThreeOsc (i);
        else if (granulizer)
        {
            for (int i = 0; i < granulizerParamCount(); ++i)
                addGranulizer (i);
            setupGranulizerModes (def);
        }
        else if (drumaxx)
        {
            addDrumaxx (0x2c1, "Master");
            for (int pad = 0; pad < 16; ++pad)
                addDrumaxx (pad * 44, "Pad " + juce::String (pad + 1));
        }
        else if (dx10)
            for (const auto& k : dx10Knobs)
                addDx10 (k);
        else if (kepler)
            for (const auto& k : keplerKnobs)
                addKepler (k);
        else if (keplerExo)
            for (const auto& k : keplerExoKnobs)
                addKepler (k);
        else if (gms)
            for (const auto& k : gmsKnobs)
                addFloat (k);
        else if (bassdrum)
            for (const auto& k : bassDrumKnobs)
                addFloat (k);
        else if (fruitkick)
            for (const auto& k : fruitKickKnobs)
                addFruitKick (k);
        else if (morphine)
            for (const auto& k : morphineKnobs)
                addFloat (k);
        else if (miniSynth)
            for (const auto& k : miniSynthKnobs)
                addFloat (k);
        else if (simSynth)
            for (const auto& k : simSynthKnobs)
                addDouble (k);
        else if (wasp || fruityDance)
            ;
        else if (slayer)
            for (const auto& k : slayerKnobs)
                addSlayer (k);
        else if (sytrus)
            for (int i = 0; i < (int) sytrus::settings().size(); ++i)
                addSytrus (i);
        else if (ogun)
        {
            for (const auto& k : ogunKnobs)
                addOgun (k);
            if (autogun)
                for (const auto& k : autogunKnobs)
                    addOgun (k);
        }
        else if (harmor)
            for (int i = 0; i < (int) harmorui::controls().size(); ++i)
                addHarmor (i);
        else if (harmless)
            for (const auto& k : harmlessKnobs)
                add (k.index, k.name, k.low, k.high);
        else if (drumsynth)
            for (const auto& k : drumSynthKnobs)
                add (k.index, k.name, k.low, k.high);
        else if (boobass)
            for (const auto& [index, name] : booBassKnobs)
                add (index, name);
        else if (sakura)
            for (const auto& [index, name] : sakuraKnobs)
                add (index, name);
        else
            for (const auto& [index, name] : drumpadKnobs)
                add (index, name);
        const auto rows = ((int) knobs.size() + gridColumns() - 1) / gridColumns(); // the grid of resized()
        setSize (gridColumns() > 7 ? 12 + gridColumns() * 100 + 8 : 720, std::max (dx10 || threeOsc ? 500 : 384, 46 + rows * 110 + 8 + (granulizerModes ? 64 : 0)));
        // round 190zv-C1 (A-PocketSuperSaw 71aa96): FL Studio Mobile's own SuperSaw page in place of the knob grid; its
        // controls edit the (hidden) knobs, so undo, automation, menus and MIDI links are the knobs' own
        if (pocketSuperSaw && ! modelKnobs.empty())
        {
            sawPage = std::make_unique<sawpage::Page> (
                [this] (int index) -> juce::Slider* {
                    for (const auto& [k, i] : modelKnobs)
                        if (i == index)
                            return k;
                    return nullptr;
                },
                [this] (int, juce::Slider& k, juce::Rectangle<int> area) {
                    if (auto* m = dynamic_cast<MenuSlider*> (&k); m != nullptr && m->onMenu != nullptr && sawPage != nullptr)
                    {
                        m->setBounds (area + sawPage->getPosition()); // (the menu opens at the page's control; the knob stays hidden)
                        m->onMenu();
                    }
                });
            for (auto& k : knobs)
                k->setVisible (false);
            addAndMakeVisible (*sawPage);
            setSize (sawPage->getWidth() + 16, sawPage->getHeight() + 16);
        }

        // a Granulizer node inside a Patcher (round 165c): no channel to drop a sample on, so its own Sample button
        if (granulizer && ref.index < 0)
        {
            sampleButton.setButtonText (tr ("Sample..."));
            const auto path = lynx::utf8text::toJuce (def.samplePath);
            ui::setHint (sampleButton, path.isEmpty() ? tr ("Choose the sample the Granulizer plays") : path);
            sampleButton.onClick = [this] {
                juce::StringArray patterns;
                for (const auto e : sampleFileExtensions)
                    patterns.add ("*." + juce::String (std::string (e)));
                chooser = lynx::ui::makeFileChooser (tr ("Sample"), juce::File(), patterns.joinIntoString (";"));
                lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                      [safe = juce::Component::SafePointer<ModelPanel> (this)] (const juce::FileChooser& fc) {
                                          if (safe == nullptr || fc.getResult() == juce::File())
                                              return;
                                          safe->loadGranulizerSample (fc.getResult());
                                      });
            };
            addAndMakeVisible (sampleButton);
            resized(); // (setSize above laid the page out before the button existed)
        }

        // FL's arrangement of the plugin's page (core/PluginLayout.cpp): the knobs at FL's places, faders and
        // switches drawn by the panel
        // (a Transistor Bass from a .flm: FL Studio Mobile's build has no sequencer, delay or reverb)
        layout = transistorBassMobile ? plugui::transistorBassFlmLayout() : plugui::instrumentLayout (def.instrument);
        if (plugui::hostedElsewhere) // (round 190pq: the description names the plugin, also on a page without a layout: Duoloom)
            hostedName = def.name;
        if (layout != nullptr && plugui::hostedElsewhere) // (round 180b: the plate prints the plugin's name)
        {
            hostedLayout = *layout;
            for (auto& item : hostedLayout.items)
                if ((item.style & plugui::enginePlate) != 0)
                    item.label = hostedName.c_str();
            layout = &hostedLayout;
        }
        // a state the engine cannot read gives no knobs: keep the plain page then
        if (layout != nullptr && ! wasp && std::none_of (knobs.begin(), knobs.end(), [this] (const auto& k) { return itemFor (k->getName()) != nullptr; }))
            layout = nullptr;
        // Issue #511 (round 190yr): a knob that also drives an X / Y pad (Harmor's Mod X / Mod Y, Ogun's) moved the value
        // but left the pad as it was drawn: the pad is repainted when the knob moves (a turn, typing, automation)
        if (layout != nullptr)
            for (const auto& item : layout->items)
                if (item.type == plugui::Item::display && juce::String (item.display) == "xy")
                    for (const auto* name : { item.param, item.param2 })
                        if (auto* k = knobFor (name))
                        {
                            auto before = std::move (k->onValueChange);
                            k->onValueChange = [this, before = std::move (before)] {
                                if (before)
                                    before();
                                repaintXyPads();
                            };
                        }
        if (layout != nullptr)
        {
            accent = flKeys ? skin::colour::azure : boobass || transistorBass ? skin::colour::ember : harmor || sytrus ? skin::colour::violet
                                                                                                                                           : skin::colour::crimson.get();
            // round 126: the page's own style (FL Keys hardware, BooBass vivid, the synths neon); round 170j: a plugin
            // with its own art (Sakura, Toxic Biohazard, Sytrus, 3x Osc) is Themed
            pageStyle = flKeys ? skin::Style::hardware : boobass || transistorBass ? skin::Style::vivid : skin::Style::neon;
            // round 190sy (coordinator review): LYNX's own drums are drawn in LYNX's own look: the default Glow kit's knobs
            // on a neutral dark panel (panelAccent / panelStyle), red only on the value arcs and the lit hit pad
            if (lynxDrum || braid) // (round 192c: Braid too)
                pageStyle = skin::Style::glow;
            pageArt = skin::artForInstrument (def.instrument);
            if (pageArt != skin::Art::none)
            {
                pageStyle = skin::Style::themed;
                artLayer = std::make_unique<skin::ArtLayer>();
                addAndMakeVisible (*artLayer);
                artLayer->setArt (pageArt, [this] { return themedNow(); });
            }
            for (auto& k : knobs)
            {
                if (k->onValueChange != nullptr) // (round 192c: what this page's own knob makes of the state is no change from outside)
                    k->onValueChange = [this, change = k->onValueChange] {
                        change();
                        rememberOwn();
                    };
                k->getProperties().set (skin::sliderProperty, (juce::int64) accent.getARGB());
                k->getProperties().set (skin::styleProperty, skin::packStyle (pageStyle, pageArt));
                const auto* item = itemFor (k->getName());
                if (item == nullptr || (item->type != plugui::Item::knob && item->type != plugui::Item::vslider && item->type != plugui::Item::hslider))
                {
                    k->setVisible (false); // edited by a switch of the panel (or not shown by FL)
                    continue;
                }
                k->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
                if (item->type == plugui::Item::vslider)
                    k->setSliderStyle (juce::Slider::LinearVertical);
                if ((item->style & plugui::springBack) != 0) // (a pitch bend wheel: back to the centre when let go)
                    k->onDragEnd = [s = k.get(), before = k->onDragEnd] {
                        s->setValue (0.5 * (s->getMinimum() + s->getMaximum()), juce::sendNotificationSync);
                        if (before)
                            before();
                    };
                if (item->type == plugui::Item::hslider)
                    k->setSliderStyle (juce::Slider::LinearHorizontal);
                k->setPopupDisplayEnabled (true, true, this);
                k->setTooltip (k->getName());
            }
            updateConditional();
            // FL's size × 1.25, at most about 1200 × 760 (big pages such as Harmor's fit a laptop screen)
            const auto f = juce::jmin (layoutScale, 1200.0f / (float) layout->width, 720.0f / (float) layout->height);
            setSize ((int) std::ceil (f * (float) layout->width) + 16, (int) std::ceil (f * (float) layout->height) + layoutTop() + 8);
        }
        // issue #152 (round 190he): the knobs follow the channel's state (a MIDI link, Init song values, undo) and play
        // their automation, as FL's editors do; the timer also follows Transistor Bass's program (round 169g2)
        rememberState();
        engine.addChangeListener (this);
        if (ref.index >= 0 && (! modelKnobs.empty() || ! partKnobs.empty() || transistorBass))
            startTimerHz (30);
        // round 190mc (discussion #202): a page opened on a Transistor Bass whose notes moved its program while no page
        // showed it starts on that program (no jump a moment after the window opens)
        if (transistorBass && ref.index >= 0)
            followTransistorBassProgram();
    }

    ~ModelPanel() override
    {
        stopTimer();
        releaseHit(); // (a window closed while the hit pad is held)
        engine.removeChangeListener (this);
    }

    // issue #152: a change of the channel's state that this page did not make (a linked controller, an Init song value,
    // undo / redo, a preset loaded elsewhere) moves the knobs; nothing is redrawn when the state is the same
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        const auto* c = channelNow();
        if (c == nullptr || (c->pluginState == seenState && c->modelParams == seenParams))
            return;
        const auto was = seenState;
        const auto wasParams = seenParams;
        rememberState();
        auto moved = false;
        const bool own = c->pluginState == ownState && c->modelParams == ownParams; // (round 192c: this page's own knob made it)
        // (round 192c: a value comes back from the state a little rounded, more so in a wide range, and a stepped control stands
        // on a whole step whatever the state holds: those are no changes)
        const auto takes = [] (float v, juce::Slider& k) {
            const auto before = k.getValue();
            if (std::abs (v - (float) before) <= 1.0e-6 * juce::jmax (1.0, k.getMaximum() - k.getMinimum()))
                return false;
            k.setValue (v, juce::dontSendNotification);
            return k.getValue() != before;
        };
        juce::Slider* one = nullptr; // (the only control that moved, and the state with nothing but its value changed)
        int count = 0;
        std::function<void (ChannelDef&)> setOne;
        for (const auto& [k, index] : modelKnobs)
            if (! k->isMouseButtonDown() && ! isAutomatedShown (k))
                if (const auto v = modelparams::rawValue (*c, index); v && takes (*v, *k))
                {
                    moved = true;
                    if (++count == 1)
                        one = k, setOne = [i = index, value = *v] (ChannelDef& d) { modelparams::setRawValue (d, i, value); };
                }
        for (const auto& [k, control] : partKnobs)
            if (! k->isMouseButtonDown() && ! isAutomatedShown (k))
                if (const auto v = drumcontrols::value (*c, *control, drumPart); v && takes (*v, *k))
                {
                    moved = true;
                    if (++count == 1)
                        one = k, setOne = [which = control, part = drumPart, value = *v] (ChannelDef& d) { drumcontrols::setValue (d, *which, value, part); };
                }
        if (count == 1 && layout != nullptr) // round 192c: a linked controller moves one control: only what shows it is painted
        {
            auto same = *c;
            same.pluginState = was, same.modelParams = wasParams;
            setOne (same);
            if (same.pluginState == c->pluginState && same.modelParams == c->modelParams)
            {
                valueMoved (*one);
                return;
            }
        }
        if (! stateKnobs.empty())
            if (const auto values = stateValues (*c); ! values.empty())
                for (const auto& [k, n] : stateKnobs)
                    if (! k->isMouseButtonDown() && n < (int) values.size() && values[(std::size_t) n])
                    {
                        const auto before = k->getValue();
                        k->setValue (*values[(std::size_t) n], juce::dontSendNotification); // (kept within the knob's range)
                        moved = moved || k->getValue() != before;
                    }
        if (moved && layout != nullptr)
            updateConditional();
        if (moved || (layout != nullptr && ! own)) // (round 192c: a picture may show what no control holds: BeepMap's, after a preset)
            repaint();
    }

    // Round 192c: 3x Osc, FL Keys, Harmor and Sytrus have no parameter table (core/ModelParams.h), so their knobs did not
    // take part in the above: after an undo the page went on showing the value that was undone (0.1.35.1 did). What the
    // knobs of stateKnobs show, by their number there; the state is read once for all of them (Sytrus's is compressed).
    // Empty: a state the engine cannot read.
    std::vector<std::optional<double>> stateValues (const ChannelDef& c) const
    {
        std::vector<std::optional<double>> values;
        if (threeOsc)
            for (int i = 0; i < threeOscParamCount(); ++i)
            {
                const auto v = threeOscParam (c.pluginState, i);
                values.push_back (v ? std::optional<double> (*v) : std::nullopt);
            }
        else if (flKeys)
        {
            if (const auto state = flkeys::parseState (c.pluginState))
                for (const auto v : state->knobs)
                    values.push_back ((double) v);
        }
        else if (harmor)
        {
            // (each look for an offset reads the whole state, and the numbers of a part lie one after the other)
            const int first[] = { harmorParamOffset (c.pluginState, -1, 0), harmorParamOffset (c.pluginState, 0, 0), harmorParamOffset (c.pluginState, 1, 0) };
            for (const auto& k : harmorui::controls())
            {
                const auto start = first[k.part + 1];
                if (start < 0)
                {
                    values.push_back (std::nullopt);
                    continue;
                }
                std::int32_t v = 0;
                std::memcpy (&v, c.pluginState.data() + start + 4 * k.index, 4);
                values.push_back (k.invert ? (double) (k.low + k.high - v) : (double) v);
            }
        }
        else if (sytrus)
            for (const auto v : sytrus::settingValues (c.pluginState))
                values.push_back ((double) v);
        return values;
    }

    // a knob of stateKnobs moved on this page: the others need not be read again, unless something else has changed meanwhile
    template <typename Change>
    void editOwn (Change&& change)
    {
        const auto* c = channelNow();
        const bool seen = c != nullptr && c->pluginState == seenState && c->modelParams == seenParams;
        ref.edit (engine, std::forward<Change> (change));
        if (seen)
            rememberState();
    }

    void rememberState()
    {
        if (const auto* c = channelNow())
        {
            seenState = c->pluginState;
            seenParams = c->modelParams;
        }
    }

    // (round 192c: the state as this page's own knob left it)
    void rememberOwn()
    {
        if (const auto* c = channelNow())
        {
            ownState = c->pluginState;
            ownParams = c->modelParams;
        }
    }

    bool isAutomatedShown (const juce::Slider* k) const
    {
        return std::find (automatedShown.begin(), automatedShown.end(), k) != automatedShown.end();
    }

    // issue #152: while the song plays, an automated knob shows its automation's value (AutomationDisplay, as the
    // Sampler's and the effects' knobs); when the automation stops driving it, it shows the channel's value again
    void showAutomation()
    {
        if (ref.index < 0 || (modelKnobs.empty() && partKnobs.empty()))
            return;
        const auto& shown = engine.getAutomationDisplay();
        if (shown.getGeneration() == shownGeneration)
            return;
        shownGeneration = shown.getGeneration();
        if (automatedShown.empty() && ! shown.any())
            return;
        const auto* c = channelNow();
        if (c == nullptr)
            return;
        std::vector<const juce::Slider*> now;
        auto moved = false;
        const auto show = [&] (juce::Slider* k, int index, std::optional<float> songRaw) {
            if (k->isMouseButtonDown())
                return;
            const auto* p = modelparams::find (instrumentKind, index);
            const auto v = shown.valueOf ({ AutomationTargetKind::channelParam, ref.index, 0, index });
            if (v && p != nullptr)
            {
                const auto before = k->getValue();
                k->setValue (p->raw (*v), juce::dontSendNotification);
                now.push_back (k);
                if (transistorBass || layout == nullptr)
                    moved = true;
                else if (k->getValue() != before) // (round 192c)
                    valueMoved (*k);
            }
            else if (isAutomatedShown (k) && songRaw)
            {
                k->setValue (*songRaw, juce::dontSendNotification);
                if (transistorBass || layout == nullptr)
                    moved = true;
                else
                    valueMoved (*k);
            }
        };
        for (const auto& [k, index] : modelKnobs)
            show (k, index, modelparams::rawValue (*c, index));
        for (const auto& [k, control] : partKnobs)
            show (k, drumcontrols::absoluteIndex (instrumentKind, *control, drumPart), drumcontrols::value (*c, *control, drumPart));
        automatedShown = std::move (now);
        if (moved && layout != nullptr)
            updateConditional();
        if (moved)
            repaint();
    }

    void timerCallback() override
    {
        if (isShowing())
        {
            showAutomation();
            updateHitLight();
        }
        else if (baseImage.isValid()) // (round 190zy-A: a hidden or minimised page keeps no base picture)
        {
            baseImage = {};
            baseKey.clear();
            baseCandidate.clear();
            baseUsable = false;
        }
        if (transistorBass && ref.index >= 0 && ++programTicks >= 3) // (10 times a second, as before)
        {
            programTicks = 0;
            followTransistorBassProgram();
        }
    }

    // Transistor Bass with its sequencer on: a note selects program = key (REA_rodada57 §2.10) and FL's editor shows
    // that program, so its knobs edit what plays. The channel's state takes the playing program (not an undo step)
    // and every knob reads it again (round 169g2)
    void followTransistorBassProgram()
    {
        const auto* c = channelNow();
        const auto instrument = engine.getChannelInstrument (ref.index);
        if (c == nullptr || instrument == nullptr)
            return;
        const auto selected = instrument->selectedProgram();
        const auto prog = transistorBassProgram (c->pluginState);
        if (selected < 0 || ! prog || prog->program == selected)
            return;
        auto next = c->pluginState;
        if (! transistorBassSelectProgram (next.edit(), selected))
            return;
        ref.edit (engine, [next = std::move (next)] (ChannelDef& d) { d.pluginState = next; }, false);
        syncKnobs (true);
        repaint();
    }

    // a knob of a listed engine parameter (round 168n): raw range of the state, automation target channelParam
    void addModelParam (const ChannelDef& def, const EngineParam& p)
    {
        auto knob = std::make_unique<MenuSlider>();
        knob->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
        knob->setRange (p.low, p.high, p.stepped ? 1.0 : 0.0);
        knob->setValue (modelparams::rawValue (def, p.index).value_or (p.low), juce::dontSendNotification);
        knob->setDoubleClickReturnValue (false, 0.0);
        knob->setName (lynx::utf8text::toJuce (p.name));
        const auto index = p.index;
        if (def.instrument == InstrumentKind::braid) // round 190yz (A-Braid 99d88b): Meld's units ('20.48 kHz', 'On', 'Saw'), not the raw number
        {
            knob->textFromValueFunction = [index] (double v) { return lynx::utf8text::toJuce (braid::paramText (index, v)); };
            knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16); // ('Basic Shapes', 'Attenuverter': 62 px)
            knob->updateText(); // (the text box was filled by setValue before the function existed)
        }
        if (def.instrument == InstrumentKind::pocketSuperSaw) // round 190zj (A-PocketSuperSaw 71aa96): FLM's units ('820 Hz', '1/4 beat', 'Ramp')
        {
            knob->textFromValueFunction = [index] (double v) { return lynx::utf8text::toJuce (pocketsaw::paramText (index, (float) v)); };
            knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 88, 16); // ('Up-down (ends twice)' shrinks; 'Tempo sync' whole)
            knob->updateText();
        }
        knob->onValueChange = [this, index, s = knob.get()] {
            ref.edit (engine, [index, v = (float) s->getValue()] (ChannelDef& c) {
                modelparams::setRawValue (c, index, v);
                natives::followControl (c, index, flStudioAccess()); // (Harmless' compression type loads its preset)
            });
            if (instrumentKind == InstrumentKind::transistorbass && (index == tbprog::program || index == tbprog::patch))
                syncKnobs (true); // (round 190mc: another program or patch: every knob shows its values)
            else if (instrumentKind == InstrumentKind::transistorbass && index >= tbseq::length) // (a step's note moves its octave)
                syncKnobs();
            if (layout != nullptr)
                valueMoved (*s);
        };
        if (ref.index >= 0) // (a Patcher node: no automation target)
        {
            const auto target = [this, index] { return AutomationTarget { AutomationTargetKind::channelParam, ref.index, 0, index }; };
            ui::setOwnMenu (*knob);
            modring::tagSlider (*knob, target()); // (round 190ox: its modulation rings)
            knob->onMenu = [this, k = knob.get(), target] { ui::showSliderMenu (*k, &engine, target()); };
            if (instrumentKind == InstrumentKind::transistorbass && (index == tbprog::sequence || index == tbprog::patch))
                knob->onMenu = [this, k = knob.get(), index] { showTransistorBassList (index == tbprog::patch, *k); }; // (FL: right-click to browse)
            if (instrumentKind == InstrumentKind::pocketSuperSaw && ! sawModeValues (index).empty()) // round 190zj: the mode's names
                knob->onMenu = [this, k = knob.get(), index, target] { showSawModeMenu (*k, index, target()); };
            knob->onDragStart = [this, target] { engine.noteTweaked (target(), true); engine.controlTweakedForUndo(); };
            knob->onDragEnd = [this, target] { engine.tweakReleased (target()); };
        }
        modelKnobs.push_back ({ knob.get(), index });
        addAndMakeVisible (*knob);
        knobs.push_back (std::move (knob));
    }

    // Round 190zj (A-PocketSuperSaw 71aa96): the values of a SuperSaw mode parameter (LYNX index), one per name, in the
    // middle of each name's interval of the engine's own law (pocketsaw::paramText reads them back); empty = not a mode
    static std::vector<float> sawModeValues (int index)
    {
        namespace f = pocketsaw::flm;
        const auto spread = [] (int n, auto valueOf) {
            std::vector<float> v;
            for (int i = 0; i < n; ++i)
                v.push_back (juce::jlimit (0.0f, 1.0f, (float) valueOf (i)));
            return v;
        };
        switch (index + 1)
        {
            case f::lfoShape: return spread (4, [] (int i) { return (float) i / 3.0f; });
            case f::lfoMode: return spread (3, [] (int i) { return ((float) i + 0.5f) / 2.0f; });
            case f::lfoDest: return spread (8, [] (int i) { return (float) i / 7.0f; });
            case f::arpMode: return spread (6, [] (int i) { return ((float) i + 0.5f) / 5.0f; });
            case f::mwDest: return spread (9, [] (int i) { return ((float) i + 0.5f) / 8.0f; });
            default: return {};
        }
    }
    // the right-click menu of a mode knob: its names (the one playing ticked), then the knob's own menu under "More..."
    void showSawModeMenu (juce::Slider& k, int index, AutomationTarget target)
    {
        juce::PopupMenu menu;
        const auto current = pocketsaw::paramText (index, (float) k.getValue());
        juce::Component::SafePointer<juce::Slider> safe (&k);
        for (const auto v : sawModeValues (index))
        {
            const auto name = pocketsaw::paramText (index, v);
            menu.addItem (lynx::utf8text::toJuce (name), true, name == current, [safe, v] {
                if (safe != nullptr)
                    safe->setValue (v, juce::sendNotificationSync);
            });
        }
        menu.addSeparator();
        menu.addItem (tr ("More..."), [this, safe, target] {
            if (safe != nullptr)
                ui::showSliderMenu (*safe, &engine, target);
        });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&k));
    }

    // round 168p: a knob of Drumaxx's selected pad / DrumSynth Live's selected key (drumcontrols' per-part control):
    // named as the control (the layout places it), editing and automating the part's engine parameter
    void addPartParam (const ChannelDef& def, const drumcontrols::Control& c)
    {
        auto knob = std::make_unique<MenuSlider>();
        knob->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knob->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
        knob->setRange (c.low, c.high, c.integer ? 1.0 : 0.0);
        knob->setValue (drumcontrols::value (def, c, drumPart).value_or (c.low), juce::dontSendNotification);
        knob->setDoubleClickReturnValue (false, 0.0);
        knob->setName (c.name);
        const auto* control = &c;
        knob->onValueChange = [this, control, s = knob.get()] {
            ref.edit (engine, [control, part = drumPart, v = (float) s->getValue()] (ChannelDef& d) { drumcontrols::setValue (d, *control, v, part); });
            if (layout != nullptr)
                valueMoved (*s);
        };
        if (ref.index >= 0)
        {
            const auto target = [this, control] {
                return AutomationTarget { AutomationTargetKind::channelParam, ref.index, 0, drumcontrols::absoluteIndex (instrumentKind, *control, drumPart) };
            };
            ui::setOwnMenu (*knob);
            modring::tagSlider (*knob, target()); // (round 190ox)
            knob->onMenu = [this, k = knob.get(), target] { ui::showSliderMenu (*k, &engine, target()); };
            knob->onDragStart = [this, target] { engine.noteTweaked (target(), true); engine.controlTweakedForUndo(); };
            knob->onDragEnd = [this, target] { engine.tweakReleased (target()); };
        }
        partKnobs.push_back ({ knob.get(), control });
        addAndMakeVisible (*knob);
        knobs.push_back (std::move (knob));
    }

    // the pad remembered for each Drumaxx channel while LYNX runs (FL's editor keeps it, not the state)
    static int& drumaxxPadOf (int channel)
    {
        static std::map<int, int> pads;
        return pads[channel];
    }

    // another pad / key selected: the part's knobs show its values (no rebuild)
    void selectPart (int part)
    {
        const auto* def = ref.get (engine);
        if (def == nullptr || part == drumPart)
            return;
        drumPart = part;
        if (drumaxx)
            drumaxxPadOf (ref.index) = part;
        if (drumsynth)
        {
            editorKey = part;
            ref.edit (engine, [part] (ChannelDef& d) { // FL keeps the selected key in the state
                if (lynx::drumSynthEditorKeyIndex < (int) d.modelParams.size())
                    d.modelParams[(std::size_t) lynx::drumSynthEditorKeyIndex] = (float) part;
            });
        }
        for (const auto& [k, c] : partKnobs)
            k->setValue (drumcontrols::value (*def, *c, drumPart).value_or (c->low), juce::dontSendNotification);
        repaint();
    }

    // the listed parameters' knobs read the channel's state again (an edit that moved other values: Transistor Bass's
    // note / octave, CLEAR, octave buttons; round 168q2)
    void syncKnobs (bool all = false)
    {
        const auto* c = channelNow();
        if (c == nullptr || modelTable == nullptr)
            return;
        for (auto& k : knobs)
            if (const auto* p = modelparams::findByName (instrumentKind, k->getName().toStdString()); p != nullptr && (all || p->index >= tbseq::length))
                if (const auto v = modelparams::rawValue (*c, p->index))
                    k->setValue (*v, juce::dontSendNotification);
    }

    // the items shown only while another control is within a range (LayoutItem::whenParam, e.g. an effect slot's
    // fields for its type): their knobs follow
    bool conditionHolds (const plugui::LayoutItem& item) const
    {
        auto holds = [this] (const char* param, float lo, float hi) {
            if (param == nullptr)
                return true;
            const auto* k = knobFor (param);
            if (k == nullptr)
                return true;
            const auto v = normalised (*k); // (0…1 over the knob's range, as the effect layouts' conditions)
            return v >= lo && (v < hi || (hi >= 1.0f && v <= hi));
        };
        return (item.page < 0 || item.page == page) && holds (item.whenParam, item.whenMin, item.whenMax)
               && holds (item.when2Param, item.when2Min, item.when2Max) && holds (item.when3Param, item.when3Min, item.when3Max);
    }

    // round 192c: a control that does nothing now (its engine or filter is off, another rate plays): drawn quiet, still usable
    bool idleNow (const plugui::LayoutItem& item) const
    {
        const auto within = [this] (const char* param, float lo, float hi) {
            const auto* k = param != nullptr ? knobFor (param) : nullptr;
            const auto v = k != nullptr ? normalised (*k) : -1.0f;
            return k != nullptr && v >= lo && (v < hi || hi >= 1.0f);
        };
        return within (item.idleParam, item.idleMin, item.idleMax) || within (item.idle2Param, item.idle2Min, item.idle2Max);
    }

    int pageCount() const { return layout != nullptr ? (int) layout->pages.size() : 0; }

    void showPage (int p)
    {
        page = p;
        updateConditional();
        repaint();
    }

    // The places of a designed page that show the value of `param` besides its own knob or fader (round 192c): its read-out,
    // switch or list, the controls that it dims or wakes, and the pictures, which may follow any value. None: the whole page
    // has to be painted again (items that come and go with the value; Transistor Bass, whose programs follow it)
    std::optional<juce::RectangleList<int>> placesOf (const juce::String& param) const
    {
        if (layout == nullptr || transistorBass)
            return std::nullopt;
        const auto name = param.toStdString();
        const auto is = [&name] (const char* other) { return other != nullptr && name == other; };
        const auto f = layoutFactor();
        juce::RectangleList<int> places;
        for (const auto& item : layout->items)
        {
            if (is (item.whenParam) || is (item.when2Param) || is (item.when3Param))
                return std::nullopt;
            const auto r = layoutRect (item);
            if (is (item.idleParam) || is (item.idle2Param)) // (with its caption, which may be wider than the control)
                places.add (r.expanded (44.0f * f, 4.0f * f).getSmallestIntegerContainer());
            else if (item.type == plugui::Item::display ? ! drumaxx : item.type != plugui::Item::knob && (is (item.param) || is (item.param2)))
                places.add (litRect (item).getSmallestIntegerContainer()); // (Drumaxx's displays name its kit and pads)
        }
        return places;
    }

    // (checks, round 192c: ChannelSettings.h)
    std::vector<ChannelPageItem> itemsShown() const
    {
        static const char* const types[] = { "section", "label", "knob", "hslider", "vslider", "radio", "tabs", "toggle", "stepper", "display", "value", "menu" };
        std::vector<ChannelPageItem> shown;
        if (layout != nullptr)
            for (const auto& item : layout->items)
                if (conditionHolds (item))
                    shown.push_back ({ (int) (&item - layout->items.data()),
                                       juce::String (types[(int) item.type]) + " " + juce::String (item.label != nullptr && *item.label != 0 ? item.label : item.param != nullptr ? item.param : item.display != nullptr ? item.display : ""),
                                       layoutRect (item).getSmallestIntegerContainer() });
        return shown;
    }
    std::vector<std::pair<juce::String, float>> itemStates() const
    {
        std::vector<std::pair<juce::String, float>> states;
        const auto add = [&states] (const char* param, float lo, float hi) {
            if (param == nullptr)
                return;
            const std::pair<juce::String, float> state (param, 0.5f * (juce::jmax (0.0f, lo) + juce::jmin (1.0f, hi)));
            if (std::find (states.begin(), states.end(), state) == states.end())
                states.push_back (state);
        };
        if (layout != nullptr)
            for (const auto& item : layout->items)
                add (item.whenParam, item.whenMin, item.whenMax), add (item.when2Param, item.when2Min, item.when2Max), add (item.when3Param, item.when3Min, item.when3Max);
        return states;
    }
    int itemCount() const { return layout != nullptr ? (int) layout->items.size() : 0; }

    // a knob of a designed page has a new value: only what shows it is painted again
    void valueMoved (const juce::Slider& k)
    {
        const auto places = placesOf (k.getName());
        if (! places)
        {
            updateConditional();
            repaint();
            return;
        }
        if (braid) // (the only page with controls that are dimmed: round 192c)
            for (const auto& item : layout->items)
                if (item.type == plugui::Item::knob && ((item.idleParam != nullptr && k.getName() == item.idleParam) || (item.idle2Param != nullptr && k.getName() == item.idle2Param)))
                    if (auto* other = knobFor (item.param))
                        if (const auto alpha = idleNow (item) ? theme::colour::disabledAlpha : 1.0f; ! juce::approximatelyEqual (other->getAlpha(), alpha))
                            other->setAlpha (alpha);
        for (const auto& r : *places)
            repaint (r);
    }

    void updateConditional()
    {
        if (layout == nullptr)
            return;
        for (auto& k : knobs)
            if (const auto* item = itemFor (k->getName()); item != nullptr && (item->type == plugui::Item::knob || item->type == plugui::Item::vslider || item->type == plugui::Item::hslider))
            {
                k->setVisible (conditionHolds (*item));
                if (item->idleParam != nullptr || item->idle2Param != nullptr)
                    k->setAlpha (idleNow (*item) ? theme::colour::disabledAlpha : 1.0f);
            }
    }

    // --- FL's arrangement ------------------------------------------------------------------------------

    static constexpr float layoutScale = 1.25f;
    // round 190in (design190ia FW-6): a designed page no longer carries the "<Name> — FL's engine…" line over its art
    // (FL draws nothing there; the line is the page's and its tab's tooltip): the art starts at the top unless the
    // sample button or the missing-files band needs the strip
    int layoutTop() const { return sampleButton.isVisible() || engineFilesMissing ? 34 : 8; }

    const plugui::LayoutItem* itemFor (const juce::String& name) const
    {
        if (layout == nullptr)
            return nullptr;
        const plugui::LayoutItem* any = nullptr;
        for (const auto& item : layout->items) // the knob / fader of the parameter first (a pad may share it)
            if (item.param != nullptr && name == item.param)
            {
                if (item.type == plugui::Item::knob || item.type == plugui::Item::vslider)
                    return &item;
                if (any == nullptr && item.type != plugui::Item::display)
                    any = &item;
            }
        return any;
    }

    // (round 192c: a page asks for every item at every paint; the place found last is looked at first)
    juce::Slider* knobFor (const char* name) const
    {
        if (name == nullptr)
            return nullptr;
        const std::string_view wanted (name);
        const auto known = knobPlaces.find (wanted);
        if (known != knobPlaces.end() && known->second < knobs.size() && knobs[known->second]->getName() == name)
            return knobs[known->second].get();
        for (std::size_t i = 0; i < knobs.size(); ++i)
            if (knobs[i]->getName() == name)
            {
                knobPlaces.insert_or_assign (std::string (wanted), i);
                return knobs[i].get();
            }
        return nullptr;
    }

    float layoutFactor() const
    {
        if (layout == nullptr)
            return 1.0f;
        return juce::jmax (0.4f, juce::jmin ((float) (getWidth() - 16) / (float) layout->width, (float) (getHeight() - layoutTop() - 8) / (float) layout->height));
    }

    // round 190pl (--demo "param:" targets): where a designed page paints the knob of a parameter
    juce::Rectangle<int> demoParamBounds (int kind, int index, int slot, int param) const override
    {
        if (layout == nullptr)
            return {};
        const AutomationTarget want { (AutomationTargetKind) kind, index, slot, param };
        for (const auto& item : layout->items)
            if (item.param != nullptr && (item.type == plugui::Item::knob || item.type == plugui::Item::vslider || item.type == plugui::Item::hslider
                                          || (braid && (item.type == plugui::Item::toggle || item.type == plugui::Item::menu)))
                && conditionHolds (item))
                if (const auto* k = knobFor (item.param))
                    if (const auto t = modring::taggedTarget (*k); t && *t == want)
                        return layoutRect (item).toNearestInt();
        return {};
    }

    // issue #511 (round 190yr): the X / Y pads of the page, with the ring that may reach past them
    void repaintXyPads()
    {
        if (layout == nullptr)
            return;
        for (const auto& item : layout->items)
            if (item.type == plugui::Item::display && juce::String (item.display) == "xy")
                repaint (layoutRect (item).expanded (8.0f * layoutFactor()).getSmallestIntegerContainer());
    }

    juce::Rectangle<float> layoutRect (const plugui::LayoutItem& item) const
    {
        const auto f = layoutFactor();
        return { 8.0f + item.x * f, (float) layoutTop() + item.y * f, item.w * f, item.h * f };
    }

    // round 190zp-a (text-fit gate): a caption box widened into the free room beside its item (ui/CaptionRoom.h) when the
    // caption does not fit it at the captions' size; inside the 32-unit margin a partial repaint redraws around an item
    juce::Rectangle<float> roomyCaption (const plugui::LayoutItem& item, juce::Rectangle<float> box,
                                         juce::Justification j = juce::Justification::centred) const
    {
        if (item.label == nullptr || *item.label == 0 || layout == nullptr)
            return box;
        const auto f = layoutFactor();
        if (textcache::stringWidth (theme::font (juce::jmax (8.0f, 9.5f * f), true), theme::caps (tr (item.label))) <= box.getWidth())
            return box;
        // round 190zy-A: kept per caption box until the layout, the size, the language or the shown items change; which
        // items show is read once per paint (paintSerial), not once per neighbour and caption
        const auto& items = layout->items;
        if (roomPaint != paintSerial || roomShown.size() != items.size())
        {
            roomPaint = paintSerial;
            std::vector<bool> shown (items.size());
            for (std::size_t k = 0; k < items.size(); ++k)
                shown[k] = conditionHolds (items[k]);
            auto geometry = std::make_tuple (layout, getWidth(), getHeight(), f, layoutTop(), lynx::i18n::current());
            if (shown != roomShown || geometry != roomGeometry)
            {
                roomShown = std::move (shown);
                roomGeometry = std::move (geometry);
                roomBoxes.clear();
            }
        }
        const RoomKey key { (int) (&item - items.data()), box.getX(), box.getY(), box.getWidth(), box.getHeight(), j.getFlags() };
        if (const auto known = roomBoxes.find (key); known != roomBoxes.end())
            return known->second;
        const auto room = ui::captionroom::widen (box, layoutRect (item), getLocalBounds().toFloat(), 30.0f * f, 3.0f * f, j, [&] (auto&& visit) {
            for (std::size_t k = 0; k < items.size(); ++k)
                if (const auto& other = items[k]; &other != &item && roomShown[k])
                {
                    // (a neighbour's own caption reaches past its item: a fader's 16 units each side, a knob's at least 52 wide)
                    auto extent = layoutRect (other);
                    if (other.label != nullptr && *other.label != 0 && (other.style & plugui::noCaption) == 0
                        && (other.type == plugui::Item::vslider || other.type == plugui::Item::hslider || other.type == plugui::Item::knob))
                    {
                        const auto box = other.type == plugui::Item::knob ? extent.expanded (juce::jmax (0.0f, 52.0f * f - extent.getWidth()) * 0.5f, 0.0f)
                                                                          : extent.expanded (16.0f * f, 0.0f);
                        // (only as far as its text needs: a short caption leaves the room to its neighbours)
                        const auto need = textcache::stringWidth (theme::font (juce::jmax (8.0f, 9.5f * f), true), theme::caps (tr (other.label)));
                        if (need > extent.getWidth())
                            extent = extent.withSizeKeepingCentre (juce::jmin (box.getWidth(), need), extent.getHeight());
                    }
                    visit (other.type == plugui::Item::section ? layoutRect (other) : extent, other.type == plugui::Item::section);
                }
        });
        roomBoxes.emplace (key, room);
        return room;
    }
    // --- round 190zy-A: the static base picture ------------------------------------------------------------------------
    // The panel's background, its canvas, the shown sections with their titles and the displays' wells, drawn as paint()
    // draws them, kept in a picture (drawn at the panel's place in its window) and copied in at each paint (the sections'
    // glass was a third to a half of a channel window's paint). Made again when the size, style, art, accent, page,
    // language, palette or the shown sections / displays change (at the 2nd paint with the same key). The picture moves the
    // sections and wells ahead of the items listed before them, so it is used only after a whole paint with it gave the
    // same pixels as one without it (samePaints); at the display's scale 1, not on macOS (as NativeEffectEditor's).
public:
    // (Linux only: on Windows JUCE 8 makes a juce::Image a Direct2D bitmap AND a software copy, and the window paints
    // at the display's scale where the picture is not used anyway; CI's Windows build measured +12-16 MB private per
    // open editor on the integrated head: round 190zy-A keeps the pictures off there and on macOS)
   #if JUCE_LINUX
    static inline bool baseCache = true;
   #else
    static inline bool baseCache = false;
   #endif
    bool usesBasePicture() const { return baseUsable && baseImage.isValid(); }
    static inline int baseAsked = 0, baseDecided = 0; // (round 192b, checks: channelBasePictureTotals)
    static inline bool baseAlways = false; // (round 192b, checks: channelBasePictureAlways)
    std::optional<ChannelBasePicture> basePictureNow() const // (round 192b, checks)
    {
        if (layout == nullptr || engineFilesMissing)
            return std::nullopt;
        auto r = baseReport;
        r.verdict = baseReport.state;
        r.state = usesBasePicture() ? ChannelBasePicture::used : baseRound >= 0 ? ChannelBasePicture::waiting : baseKey.empty() ? ChannelBasePicture::notAsked : baseReport.state;
        r.elements = r.inTurn = 0;
        for (const auto& item : layout->items)
            if (baseElement (item))
                ++r.elements, r.inTurn += inBase (item) ? 0 : 1;
        return r;
    }

private:
    ChannelBasePicture baseReport;
    juce::Image baseImage;
    std::vector<std::int64_t> baseKey, baseCandidate;
    bool baseUsable = false, based = false;
    skin::EditorCacheUse editorCacheUse; // (round 190zy-A: the skin's pictures emptied a while after the last editor closes)

    bool paintBase (juce::Graphics& g)
    {
        if (baseMode == 1 || ! baseCache || ! ui::paintCache() || layout == nullptr || engineFilesMissing || getWidth() <= 0 || getHeight() <= 0
            || g.getInternalContext().getPhysicalPixelScaleFactor() != 1.0f)
            return false;
        if (baseMode == 2) // (the base check's paint with the picture just made)
        {
            if (usesBasePicture())
                g.drawImageAt (baseImage, 0, 0);
            return usesBasePicture();
        }
        // (where this lies in its window: the base is drawn there, as the window's paint draws it)
        const auto off = baseOffset();
        if (off.x < 0 || off.y < 0 || off.x > getWidth() || off.y > getHeight())
            return false;
        auto key = baseKeyNow (off);
        if (key != baseKey)
        {
            // (made at the second paint in a row with the same key: the first frame of an editor, and each frame of a
            // resize drag, is drawn straight, without the picture's extra work)
            if (key != baseCandidate)
            {
                baseCandidate = std::move (key);
                baseImage = {};
                baseUsable = false;
                return false;
            }
            // Round 192b: the picture and its check ran in this paint: the page's second frame cost four times the first (3x
            // Osc 141 M instructions, SimSynth 505 M). They run from the message loop now, as the effect editors' do since
            // 191x; this frame is drawn straight, and the frames after the check use the picture
            baseKey = std::move (key);
            baseImage = {};
            baseUsable = false;
            fontsAfterSections.clear();
            baseRound = 0;
            ++baseAsked;
            deferBaseCheck();
        }
        if (! usesBasePicture())
            return false;
        g.drawImageAt (baseImage, 0, 0);
        return true;
    }
    juce::Point<int> baseOffset() const
    {
        const auto* top = getTopLevelComponent();
        return top != nullptr && top != this ? top->getLocalPoint (this, juce::Point<int>()) : juce::Point<int>();
    }
    std::vector<std::int64_t> baseKeyNow (juce::Point<int> off) const
    {
        const auto& items = layout->items;
        const auto canvasStyle = themedNow() ? skin::Style::themed : skin::style();
        const auto itemStyle = skin::resolve (panelStyle(), pageArt);
        std::vector<std::int64_t> key { getWidth(), getHeight(), off.x, off.y, (std::int64_t) panelAccent().getARGB(), (std::int64_t) theme::colour::bg2.getARGB(),
                                        (std::int64_t) canvasStyle, (std::int64_t) itemStyle, (std::int64_t) pageArt, page, layoutTop(),
                                        (std::int64_t) (std::intptr_t) layout, (std::int64_t) theme::paletteStampNow(), skin::reducedEffects() ? 1 : 0,
                                        lynx::i18n::current().hashCode64(), ui::pictureLossCount() };
        for (int i = 0; i < (int) items.size(); ++i)
            if (baseElement (items[(std::size_t) i]))
                key.push_back (i);
        // (and which other items show: one appearing ahead of a section changes the order the base takes over)
        std::int64_t shownBits = 0;
        for (int i = 0; i < (int) items.size(); ++i)
        {
            const auto& it = items[(std::size_t) i]; // (an item without a page or condition always shows)
            const auto conditional = it.page >= 0 || it.whenParam != nullptr || it.when2Param != nullptr || it.when3Param != nullptr;
            shownBits = shownBits * 3 + (conditional && conditionHolds (it) ? 1 : 0);
            if ((i & 31) == 31)
            {
                key.push_back (shownBits);
                shownBits = 0;
            }
        }
        key.push_back (shownBits);
        return key;
    }
    // (drawn at the panel's place in its window, as on screen: gradients round by device coordinates)
    void makeBasePicture (juce::Point<int> off)
    {
        juce::Image image (juce::Image::ARGB, off.x + getWidth(), off.y + getHeight(), true);
        {
            juce::Graphics ig (image);
            ig.setOrigin (off);
            ig.reduceClipRegion (getLocalBounds());
            ig.fillAll (theme::colour::bg2);
            {
                const skin::StyleScope styleScope (themedNow() ? skin::Style::themed : skin::style(), pageArt);
                skin::canvas (ig, getLocalBounds().toFloat(), panelAccent());
            }
            const skin::StyleScope styleScope (skin::resolve (panelStyle(), pageArt), pageArt);
            for (const auto& item : layout->items)
                if (inBase (item))
                    paintBaseElement (ig, item);
        }
        baseImage = off.isOrigin() ? image : image.getClippedImage ({ off.x, off.y, getWidth(), getHeight() });
    }

    // Round 192b: the check of a new layout, a round of it at each turn of the message loop
    bool baseCheckPosted = false;
    int baseRound = -1; // (-1: nothing to check)
    void deferBaseCheck()
    {
        if (std::exchange (baseCheckPosted, true))
            return;
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<ModelPanel> (this)] {
            if (safe == nullptr)
                return;
            safe->baseCheckPosted = false;
            if (safe->runBaseCheckRound())
                safe->deferBaseCheck();
        });
    }

public:
    bool runPendingBaseCheck() // (the harnesses: the whole check at once, without the loop's other messages)
    {
        if (baseRound < 0)
            return false;
        while (runBaseCheckRound()) {}
        return true;
    }

private:
    // true: another round is needed
    bool runBaseCheckRound()
    {
        if (baseRound < 0)
            return false;
        const auto round = std::exchange (baseRound, -1);
        const auto off = baseOffset();
        // (what changed since the paint that asked for it, e.g. a resize or another page: its next paints ask again)
        if (! baseCache || ! ui::paintCache() || layout == nullptr || engineFilesMissing || getWidth() <= 0 || getHeight() <= 0 || baseKey != baseKeyNow (off))
        {
            baseKey.clear();
            baseCandidate.clear();
            return false;
        }
        // (round 191t: the elements drawn in their turn, per layout; round 192b: remembered for the layout's next editor, so
        // its check needs no rounds to find them again)
        static std::map<const void*, std::vector<char>> droppedBefore;
        if (baseDroppedLayout != layout)
        {
            const auto known = droppedBefore.find (layout);
            baseDropped = known != droppedBefore.end() && known->second.size() == layout->items.size() ? known->second : std::vector<char> (layout->items.size(), 0);
            baseDroppedLayout = layout;
        }
        if (round == 0)
            dropBaseOverlaps();
        baseUsable = true; // (and then the whole-paint check)
        makeBasePicture (off);
        // The whole paint with the picture must be the paint without it (what a section's title leaves to the items after it,
        // e.g. its font, is part of it: Poizone's mode buttons): checked once per key, else the panel draws as before. Round
        // 191t: where they differ, the latest base element there leaves the picture and is drawn in its turn, and the check
        // runs again (up to 3 times); nothing to leave: refused
        juce::Rectangle<int> differs;
        auto paysOff = true;
        auto same = samePaints (off, &differs, &paysOff);
        const auto again = ! same && round < 3 && dropBaseElementAt (differs, off);
        // (with elements drawn in their turn, the picture must still make the paint cheaper)
        baseReport.state = same ? ChannelBasePicture::used : ChannelBasePicture::differs;
        if (same && ! paysOff && ! baseAlways && std::find (baseDropped.begin(), baseDropped.end(), (char) 1) != baseDropped.end())
        {
            baseReport.state = ChannelBasePicture::noGain;
            static const bool diag = juce::SystemStats::getEnvironmentVariable ("LYNX_BASE_DIAG", {}) == "1";
            if (diag)
                std::fprintf (stderr, "BASE_DIAG panel: refused, the picture does not make the paint cheaper\n");
            same = false;
        }
        if (! same)
        {
            baseImage = {};
            baseUsable = false;
        }
        baseReport.decisions += again ? 0 : 1;
        baseDecided += again ? 0 : 1;
        if (again)
            baseRound = round + 1;
        else if (layout != &hostedLayout) // (this panel's own: its address says nothing about another panel's)
            droppedBefore[layout] = baseDropped;
        return again;
    }

    // an item listed ahead of a section or well whose own rectangle meets it: what it draws there may move with a value,
    // which the whole-paint check sees in one state only. Round 191t: that element leaves the picture and is drawn in its
    // turn (it refused the whole picture before)
    void dropBaseOverlaps()
    {
        const auto& items = layout->items;
        for (int i = 0; i < (int) items.size(); ++i)
            if (inBase (items[(std::size_t) i]))
                for (int k = 0; k < i; ++k)
                    if (! baseElement (items[(std::size_t) k]) && items[(std::size_t) k].type != plugui::Item::section && conditionHolds (items[(std::size_t) k])
                        && layoutRect (items[(std::size_t) k]).intersects (layoutRect (items[(std::size_t) i]).expanded (2.0f)))
                    {
                        dropBaseElement (i);
                        break;
                    }
    }
    // element `i` drawn in its turn, and every later base element it meets (else that one would lie under it)
    void dropBaseElement (int i)
    {
        const auto& items = layout->items;
        if (i < 0 || i >= (int) baseDropped.size() || baseDropped[(std::size_t) i] != 0)
            return;
        baseDropped[(std::size_t) i] = 1;
        for (int j = i + 1; j < (int) items.size(); ++j)
            if (inBase (items[(std::size_t) j]) && layoutRect (items[(std::size_t) j]).intersects (layoutRect (items[(std::size_t) i]).expanded (2.0f)))
                dropBaseElement (j);
    }
    // (the whole-paint check found `differs`, in its picture's pixels) the latest base element there leaves the picture
    bool dropBaseElementAt (juce::Rectangle<int> differs, juce::Point<int> off)
    {
        const auto local = differs.translated (-off.x, -off.y).toFloat();
        const auto& items = layout->items;
        for (int i = (int) items.size(); --i >= 0;)
            if (inBase (items[(std::size_t) i]) && layoutRect (items[(std::size_t) i]).expanded (6.0f).intersects (local))
            {
                static const bool diag = juce::SystemStats::getEnvironmentVariable ("LYNX_BASE_DIAG", {}) == "1";
                if (diag)
                    std::fprintf (stderr, "BASE_DIAG panel: element %d '%s' drawn in its turn (the paints differ in %s)\n", i,
                                  items[(std::size_t) i].label ? items[(std::size_t) i].label : "", differs.toString().toRawUTF8());
                dropBaseElement (i);
                return true;
            }
        return false;
    }
    std::vector<char> baseDropped; // (round 191t: the base elements drawn in their turn, for baseDroppedLayout)
    const void* baseDroppedLayout = nullptr;
    int baseMode = 0; // (1: paint() without the picture, 2: with the one made, as it is: samePaints)
    // the font a section's title leaves in the Graphics (drawn once into a 1 px picture; kept with the base picture)
    std::map<const plugui::LayoutItem*, juce::Font> fontsAfterSections;
    juce::Font fontAfterSection (const plugui::LayoutItem& item)
    {
        if (const auto known = fontsAfterSections.find (&item); known != fontsAfterSections.end())
            return known->second;
        juce::Image dummy (juce::Image::ARGB, 1, 1, true);
        juce::Graphics dg (dummy);
        paintBaseElement (dg, item);
        return fontsAfterSections.emplace (&item, dg.getCurrentFont()).first->second;
    }
    // the panel's own paint (not its children) without and with the base picture, at its place in its window: the same?
    bool samePaints (juce::Point<int> off, juce::Rectangle<int>* differs = nullptr, bool* paysOff = nullptr)
    {
        const auto basedBefore = based;
        const auto render = [this, off] (int mode) {
            juce::Image image (juce::Image::ARGB, off.x + getWidth(), off.y + getHeight(), true);
            {
                juce::Graphics vg (image);
                vg.setOrigin (off);
                vg.reduceClipRegion (getLocalBounds()); // (as the window's paint clips it)
                const juce::ScopedValueSetter<int> using_ (baseMode, mode);
                paint (vg);
            }
            return image;
        };
        const skin::ScopedStretchPicturesFrozen frozen; // (round 191t: both paints draw each stretched sprite the same way)
        const basediag::PaintCost cost;
        const auto without = render (1);
        const auto withoutCost = cost.now();
        const auto with = render (2);
        const auto withCost = cost.now() - withoutCost;
        if (paysOff != nullptr)
            *paysOff = withCost < withoutCost;
        baseReport.without = withoutCost, baseReport.with = withCost, baseReport.instructions = cost.counts();
        based = basedBefore;
        const juce::Image::BitmapData a (without, juce::Image::BitmapData::readOnly), b (with, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < a.height; ++y)
            if (std::memcmp (a.getLinePointer (y), b.getLinePointer (y), (std::size_t) (a.width * a.pixelStride)) != 0)
            {
                static const bool diag = juce::SystemStats::getEnvironmentVariable ("LYNX_BASE_DIAG", {}) == "1";
                if (diag)
                {
                    std::fprintf (stderr, "BASE_DIAG panel: the paint with the base differs from the paint without it, row %d\n", y);
                    basediag::dump ("panel-" + getName().retainCharacters ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"), without, with); // (round 191t)
                }
                if (differs != nullptr)
                    *differs = basediag::differingBox (a, b, y);
                return false;
            }
        return true;
    }

    // the base picture's elements: the shown sections (with their titles) and the shown displays' wells, drawn as
    // paintLayout draws them (inside its style scope)
    bool baseElement (const plugui::LayoutItem& item) const
    {
        return (item.type == plugui::Item::section || item.type == plugui::Item::display) && conditionHolds (item);
    }
    // (round 191t: a base element, unless drawn in its turn)
    bool inBase (const plugui::LayoutItem& item) const
    {
        if (! baseElement (item))
            return false;
        if (layout == nullptr || baseDroppedLayout != layout || layout->items.empty() || &item < layout->items.data() || &item >= layout->items.data() + layout->items.size())
            return true;
        const auto i = (std::size_t) (&item - layout->items.data());
        return ! (i < baseDropped.size() && baseDropped[i] != 0);
    }
    void paintBaseElement (juce::Graphics& g, const plugui::LayoutItem& item)
    {
        const auto f = layoutFactor();
        const auto r = layoutRect (item);
        if (item.type == plugui::Item::display)
        {
            skin::well (g, r, theme::radius::md * f);
            return;
        }
        skin::section (g, r, theme::radius::lg * f, (item.style & plugui::raised) != 0, panelAccent());
        if (item.label != nullptr && (item.style & plugui::boxed) == 0)
            skin::sectionTitle (g, r.withHeight (16.0f * f).translated (0.0f, 1.0f * f), theme::caps (tr (item.label)), panelAccent(), juce::jmax (8.0f, 10.0f * f));
    }

public:
    // (round 190zy-A: roomyCaption's memory; paintSerial counts paintLayout() calls)
    using RoomKey = std::tuple<int, float, float, float, float, int>;
    mutable std::map<RoomKey, juce::Rectangle<float>> roomBoxes;
    mutable std::vector<bool> roomShown;
    mutable std::tuple<const plugui::Layout*, int, int, float, int, juce::String> roomGeometry { nullptr, 0, 0, 0.0f, 0, {} };
    mutable std::uint64_t roomPaint = 0;
    std::uint64_t paintSerial = 0;

    // round 190zp-a: the language's short form of a caption that does not fit `box` even at the captions' 7 px floor
    // ("@knob caption: <English>", ui/CaptionRoom.h); empty: the caption as it is
    juce::String briefCaption (const plugui::LayoutItem& item, juce::Rectangle<float> box) const
    {
        if (item.label == nullptr || *item.label == 0)
            return {};
        // (round 190zx: at the floor the captions really shrink to, 7 px times the layout's scale: a scaled editor such as
        // Drumaxx drew "RETR..." at 10 px while this measured at 7 px)
        if (textcache::stringWidth (theme::font (juce::jmax (7.0f, 7.0f * layoutFactor()), true), theme::caps (tr (item.label))) + 1.0f <= (float) box.toNearestInt().getWidth()) // (as it is drawn: whole pixels)
            return {};
        return ui::captionroom::shortForm (item.label);
    }

    static float normalised (const juce::Slider& k)
    {
        const auto range = k.getMaximum() - k.getMinimum();
        return range > 0.0 ? (float) ((k.getValue() - k.getMinimum()) / range) : 0.0f;
    }

    static void setNormalised (juce::Slider& k, float v)
    {
        k.setValue (k.getMinimum() + (double) v * (k.getMaximum() - k.getMinimum()), juce::sendNotificationSync);
    }

    // a switch or list drawn by the page. Braid's were knobs until round 192c: as those they are the last control touched
    // (links, automation) and one undo step
    void setDrawn (juce::Slider& k, float v)
    {
        if (braid && k.onDragStart != nullptr)
            k.onDragStart();
        setNormalised (k, v);
        if (braid && k.onDragEnd != nullptr)
            k.onDragEnd();
    }

    // the radio's option cell (grids fill row by row)
    juce::Rectangle<float> optionCell (const plugui::LayoutItem& item, int o, int count) const
    {
        const auto r = layoutRect (item);
        const auto columns = juce::jmax (1, item.columns);
        const auto rows = (count + columns - 1) / columns;
        const auto w = r.getWidth() / (float) columns, h = r.getHeight() / (float) juce::jmax (1, rows);
        return { r.getX() + w * (float) (o % columns), r.getY() + h * (float) (o / columns), w, h };
    }

    // the button drawn in a cell: 3 units smaller all round; in a tight row (PoiZone's six LFO targets) the gap above and
    // below gives way to the text, down to 1 unit (round 192b: 6 units high, the button cut its text at the top and bottom).
    // The letters stay off the button's rim when the text has at most `textShare` of its height
    static constexpr float textShare = 0.85f;
    juce::Rectangle<float> buttonIn (juce::Rectangle<float> cell, float textHeight) const
    {
        const auto f = layoutFactor();
        return cell.reduced (3.0f * f, juce::jlimit (f, 3.0f * f, (cell.getHeight() - textHeight / textShare) * 0.5f));
    }

    juce::Rectangle<float> optionButton (const plugui::LayoutItem& item, int o, int count, float textHeight) const
    {
        const auto cell = optionCell (item, o, count);
        return item.columns > 0 ? cell.reduced (3.0f * layoutFactor()) : buttonIn (cell, textHeight);
    }

    // a tabs item's segment o of `count` (left to right)
    juce::Rectangle<float> tabCell (const plugui::LayoutItem& item, int o, int count) const
    {
        const auto r = layoutRect (item);
        const auto w = r.getWidth() / (float) juce::jmax (1, count);
        return { r.getX() + w * (float) o, r.getY(), w, r.getHeight() };
    }

    // An item's rectangle and the light around it (round 192c): in a page's own art a lit button shines 0.75 of its longer side
    // around its centre (artkit::button), over its neighbours
    juce::Rectangle<float> litRect (const plugui::LayoutItem& item) const
    {
        auto reach = layoutRect (item).expanded (4.0f * layoutFactor());
        const auto add = [&reach] (juce::Rectangle<float> cell) {
            const auto d = 1.5f * juce::jmax (cell.getWidth(), cell.getHeight()) + 2.0f;
            reach = reach.getUnion (juce::Rectangle<float> (d, d).withCentre (cell.getCentre()));
        };
        if (item.type == plugui::Item::toggle && (item.style & plugui::boxed) != 0)
            add (layoutRect (item));
        else if (item.type == plugui::Item::tabs || item.type == plugui::Item::radio)
        {
            const auto count = (int) plugui::optionLabels (item).size();
            for (int o = 0; o < count; ++o)
                add (item.type == plugui::Item::tabs ? tabCell (item, o, count) : optionCell (item, o, count));
        }
        return reach;
    }

    // The items that a radio list may take its font from: it draws with the one that the item before it leaves (round 192c). A
    // partial repaint must not skip them, or the list's words change size; the walk ends at an item that always sets a font
    const std::vector<char>& fontGivers()
    {
        if (fontGiversOf != layout || fontGiverMarks.size() != layout->items.size())
        {
            fontGiversOf = layout;
            fontGiverMarks.assign (layout->items.size(), 0);
            for (std::size_t i = 0; i < layout->items.size(); ++i)
                if (layout->items[i].type == plugui::Item::radio)
                    for (auto j = i; j-- > 0;)
                    {
                        const auto& before = layout->items[j];
                        fontGiverMarks[j] = 1;
                        const auto named = before.label != nullptr && *before.label != 0;
                        const auto captioned = named && (before.style & plugui::noCaption) == 0
                                               && (before.type == plugui::Item::knob || before.type == plugui::Item::vslider || before.type == plugui::Item::hslider);
                        if (before.whenParam == nullptr && before.when2Param == nullptr && before.when3Param == nullptr
                            && (captioned || (named && before.type == plugui::Item::section && (before.style & plugui::boxed) == 0)))
                            break;
                    }
        }
        return fontGiverMarks;
    }
    const plugui::Layout* fontGiversOf = nullptr;
    std::vector<char> fontGiverMarks;

    // a small drawing of an oscillator shape (3x Osc's shape buttons)
    static void drawShape (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& name)
    {
        juce::Path p;
        const auto x0 = r.getX(), w = r.getWidth(), yc = r.getCentreY(), a = r.getHeight() * 0.5f;
        const auto n = 48;
        for (int i = 0; i <= n; ++i)
        {
            const auto t = (float) i / (float) n;
            float y = 0.0f;
            if (name == "Sine") y = std::sin (t * juce::MathConstants<float>::twoPi);
            else if (name == "Square") y = t < 0.5f ? 1.0f : -1.0f;
            else if (name == "Rounded") y = t < 0.46f ? 1.0f - 2.0f * std::pow (0.997f, t * 16384.0f) : (t < 0.83f ? 1.0f : -1.0f);
            else if (name == "Triangle") y = t < 0.25f ? 4.0f * t : (t < 0.75f ? 2.0f - 4.0f * t : 4.0f * t - 4.0f);
            else if (name == "Saw") y = 2.0f * t - 1.0f;
            else if (name == "Noise") y = std::sin ((float) i * 12.9898f) * std::cos ((float) i * 4.1414f) * 1.6f;
            else /* custom */ y = std::sin (t * juce::MathConstants<float>::twoPi * 3.0f) * std::exp (-std::abs (t - 0.5f) * 5.0f);
            y = juce::jlimit (-1.0f, 1.0f, y);
            const juce::Point<float> pt { x0 + w * t, yc - a * y };
            if (i == 0)
                p.startNewSubPath (pt);
            else
                p.lineTo (pt);
        }
        g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // round 170j: the page draws its own art right now (Settings may force another style)
    bool themedNow() const { return pageArt != skin::Art::none && skin::resolve (pageStyle, pageArt) == skin::Style::themed; }
    juce::Colour pageAccent() const { return themedNow() ? skin::artAccent (pageArt) : accent.get(); }
    // the panel's own tint (canvas, sections): the page's accent, or for LYNX's drums a neutral grey, so the red is the
    // accent of the values only (round 190sy)
    juce::Colour panelAccent() const { return lynxDrum || braid ? juce::Colour (0xff5b606b) : pageAccent(); }
    // the style the panel (sections, captions) is drawn in: the page's, but LYNX's drums keep Neon's flat sections in
    // the neutral grey (Glow's gradient sections cost +50 % a page paint; their knobs stay Glow's), round 190sy
    skin::Style panelStyle() const
    {
        return lynxDrum || braid ? skin::Style::neon : pageStyle;
    }

    // where the art's moving part lives: next to the plugin's big name (Toxic's trefoil, Sytrus's figure, 3x Osc's
    // scope); Sakura's petals fall in the band of the branch, above the first row of sections (a small area to repaint)
    juce::Rectangle<float> artStage() const
    {
        if (layout == nullptr)
            return {};
        const auto f = layoutFactor();
        if (pageArt == skin::Art::sakura)
        {
            auto top = (float) getHeight();
            for (const auto& item : layout->items)
                if (item.type == plugui::Item::section && layoutRect (item).getY() > (float) getHeight() * 0.18f)
                    top = juce::jmin (top, layoutRect (item).getY());
            return { 0.0f, 30.0f, (float) getWidth(), juce::jmax (40.0f, top - 30.0f) };
        }
        for (const auto& item : layout->items)
            if (item.type == plugui::Item::label && item.label != nullptr && (item.style & plugui::dim) != 0 && item.h * f > 30.0f * f
                && juce::String (item.label).length() > 2)
            {
                const auto r = layoutRect (item);
                const auto w = lynx::textcache::stringWidth (theme::font (r.getHeight() * 0.6f, true), item.label);
                const auto left = (item.style & plugui::alignLeft) != 0;
                const auto x0 = left ? r.getX() : r.getRight() - juce::jmin (w, r.getWidth());
                if (pageArt == skin::Art::toxic)
                {
                    // (round 192b: in the room between the section on its left and the name. It lay over the Glide TIME knob)
                    auto from = 0.0f;
                    for (const auto& other : layout->items)
                        if (const auto o = layoutRect (other); other.type == plugui::Item::section && o.getRight() <= r.getX() && o.getY() < r.getBottom() && o.getBottom() > r.getY())
                            from = juce::jmax (from, o.getRight());
                    const auto side = juce::jmin (r.getHeight() * 1.3f, x0 - from - 4.0f * f);
                    return juce::Rectangle<float> (side, side).withCentre ({ (from + x0) * 0.5f, r.getCentreY() });
                }
                juce::Rectangle<float> stage { left ? x0 + w + 12.0f : x0 - r.getHeight() * 2.6f - 12.0f, r.getY() - r.getHeight() * 0.1f, r.getHeight() * 2.6f, r.getHeight() * 1.2f };
                // round 192c: it keeps clear of the knobs beside it and their captions (Harmor's bars ran over "Wet")
                if (! left)
                    for (const auto& k : layout->items)
                        if (k.type == plugui::Item::knob && k.page < 0)
                        {
                            const auto cell = layoutRect (k).expanded (4.0f * f, 0.0f);
                            if (cell.withBottom (cell.getBottom() + 18.0f * f).intersects (stage) && cell.getRight() < stage.getCentreX())
                                stage.setLeft (juce::jmax (stage.getX(), cell.getRight()));
                        }
                return stage;
            }
        return {};
    }

    // Round 190zj (paint gate): the height a text is drawn at — its font's when it fits (drawn as before: drawText /
    // drawFittedText), else the largest of ui::drawFittingText's 0.5 px steps down to `floor` that fits (its "…" only
    // below the floor) — measured once per text, font height and width (most never change), so a page paints with one
    // text layout per text, as before the fitting
    float fittedHeight (const juce::String& text, const juce::Font& font, float width, float floor)
    {
        const auto key = (std::uint64_t) text.hashCode64() * 0x9e3779b97f4a7c15ull ^ (std::uint64_t) juce::roundToInt (font.getHeight() * 64.0f) << 20
                         ^ (std::uint64_t) juce::roundToInt (width * 4.0f) ^ (std::uint64_t) juce::roundToInt (floor * 64.0f) << 40;
        if (const auto it = fitCache.find (key); it != fitCache.end())
            return it->second;
        if (fitCache.size() > 4096)
            fitCache.clear();
        auto h = font.getHeight();
        for (auto w = lynx::textcache::stringWidth (font, text); w > width && h > floor;)
        {
            h = juce::jmax (floor, h - 0.5f);
            w = lynx::textcache::stringWidth (font.withHeight (h), text);
        }
        fitCache.emplace (key, h);
        return h;
    }
    std::unordered_map<std::uint64_t, float> fitCache;

    void paintLayout (juce::Graphics& g)
    {
        ++paintSerial; // (round 190zy-A: roomyCaption reads which items show once per paint)
        using namespace theme;
        const skin::StyleScope styleScope (skin::resolve (panelStyle(), pageArt), pageArt);
        const auto accent = pageAccent(); // (the art's own light when Themed)
        const auto f = layoutFactor();
        const auto* found = ref.get (engine);
        if (found == nullptr)
            return;
        const auto& def = *found;
        const auto caption = [&] (const char* text, juce::Rectangle<float> r, bool dimmed, juce::Justification j) {
            if (text == nullptr || *text == 0)
                return;
            g.setColour (dimmed ? colour::textDisabled : colour::textSecondary);
            // round 190zj (A-Kepler bab9ea / A-KeplerExo 12f7bc): the caption shrinks to 7 px before any "…"
            const auto captionFont = font (juce::jmax (8.0f, 9.5f * f), true);
            const auto shown = caps (tr (text));
            const auto h = fittedHeight (shown, captionFont, (float) r.toNearestInt().getWidth(), juce::jmax (7.0f, 7.0f * f)); // (as it is drawn: whole pixels)
            g.setFont (h == captionFont.getHeight() ? captionFont : captionFont.withHeight (h));
            lynx::textcache::drawFittedText (g, shown, r.toNearestInt(), j, 1, 1.0f);
            if (h != captionFont.getHeight())
                g.setFont (captionFont); // (the items after it draw with the caption's font, as before)
        };

        const auto& givesFont = fontGivers();
        for (const auto& item : layout->items)
        {
            if (! conditionHolds (item))
                continue;
            const auto r = layoutRect (item);
            // round 170j: a partial repaint (the art's petals) draws only the items it touches (captions may hang
            // up to ~26 units past an item's sides)
            if ((givesFont[(std::size_t) (&item - layout->items.data())] == 0 || channelPageSkipsFonts())
                && ! g.clipRegionIntersects (r.expanded (32.0f * f, 8.0f * f).getSmallestIntegerContainer())
                && ! g.clipRegionIntersects (litRect (item).getSmallestIntegerContainer())) // (round 192c: nor a neighbour's light)
                continue;
            const auto quiet = idleNow (item); // round 192c
            const auto dimmed = quiet || (item.style & plugui::dim) != 0;
            auto* k = knobFor (item.param);
            switch (item.type)
            {
                case plugui::Item::tabs: // a row of segmented buttons (round 168n); pageTabs: the layout's pages
                    if ((item.style & plugui::pageTabs) != 0)
                    {
                        const auto labels = plugui::optionLabels (item);
                        for (int o = 0; o < (int) labels.size(); ++o)
                        {
                            const auto cell = tabCell (item, o, (int) labels.size()).reduced (1.5f * f, 2.0f * f);
                            skin::button (g, cell, o == page, false, accent, radius::sm * f);
                            g.setColour (o == page ? skin::litText (accent) : colour::textSecondary);
                            // (round 190zp-a, text-fit gate: GMS's "Cr…" / "Fla…": the 7 px floor before any "…")
                            ui::drawFittingText (g, choiceShown190zz (item, labels, o), cell.reduced (2.0f * f, 0.0f), juce::Justification::centred,
                                                 font (juce::jmax (8.0f, juce::jmin (11.0f * f, cell.getHeight() * 0.62f)), true), 7.0f);
                        }
                    }
                    else if (k != nullptr)
                    {
                        const auto labels = plugui::optionLabels (item);
                        const auto chosen = plugui::optionAt (item, normalised (*k));
                        for (int o = 0; o < (int) labels.size(); ++o)
                        {
                            const auto cell = tabCell (item, o, (int) labels.size()).reduced (1.5f * f, 2.0f * f);
                            skin::button (g, cell, o == chosen, false, accent, radius::sm * f);
                            g.setColour (o == chosen ? skin::litText (accent) : colour::textSecondary);
                            // (round 190zp-a, text-fit gate: GMS's "Cr…" / "Fla…": the 7 px floor before any "…")
                            ui::drawFittingText (g, choiceShown190zz (item, labels, o), cell.reduced (2.0f * f, 0.0f), juce::Justification::centred,
                                                 font (juce::jmax (8.0f, juce::jmin (11.0f * f, cell.getHeight() * 0.62f)), true), 7.0f);
                        }
                    }
                    break;
                case plugui::Item::menu: // a choice list: the current option and ▾ (round 168n)
                    if (k != nullptr)
                    {
                        const auto labels = plugui::optionLabels (item);
                        const auto chosen = plugui::optionAt (item, normalised (*k));
                        auto box = r;
                        if (item.label != nullptr && (item.style & plugui::noCaption) == 0)
                            caption (item.label, box.removeFromTop (12.0f * f), dimmed, juce::Justification::centredLeft);
                        skin::valuePlate (g, box, radius::sm * f);
                        g.setColour (quiet ? colour::textDisabled : colour::textPrimary);
                        const auto text = choiceShown190zz (item, labels, chosen);
                        ui::drawFittingText (g, text, box.reduced (4.0f * f, 0.0f).withTrimmedRight (10.0f * f), juce::Justification::centredLeft,
                                             font (juce::jmax (8.0f, juce::jmin (11.0f * f, box.getHeight() * 0.62f)), true), 7.0f); // (round 190zp-a)
                        g.setColour (colour::textSecondary);
                        g.drawText (juce::String::fromUTF8 ("\xe2\x96\xbe"), box.withTrimmedLeft (box.getWidth() - 12.0f * f), juce::Justification::centred, false);
                    }
                    break;
                case plugui::Item::value: // the control's value as text (round 168n)
                    if (k != nullptr)
                    {
                        skin::valuePlate (g, r, radius::sm * f);
                        g.setColour (quiet ? colour::textDisabled : colour::textPrimary);
                        ui::drawFittingText (g, k->getTextFromValue (k->getValue()), r.reduced (3.0f * f, 0.0f),
                                             (item.style & plugui::alignLeft) != 0 ? juce::Justification::centredLeft : juce::Justification::centred,
                                             font (juce::jmax (8.0f, juce::jmin (11.0f * f, r.getHeight() * 0.7f)), true), 7.0f); // (round 190zp-a)
                    }
                    break;
                case plugui::Item::section:
                    if (based && inBase (item)) // (round 190zy-A: in the base picture; the items after it get the font its title leaves)
                    {
                        if (item.label != nullptr && (item.style & plugui::boxed) == 0)
                            g.setFont (fontAfterSection (item));
                        break;
                    }
                    skin::section (g, r, radius::lg * f, (item.style & plugui::raised) != 0, panelAccent());
                    if (item.label != nullptr && (item.style & plugui::boxed) == 0)
                        skin::sectionTitle (g, r.withHeight (16.0f * f).translated (0.0f, 1.0f * f), caps (tr (item.label)), panelAccent(), juce::jmax (8.0f, 10.0f * f));
                    break;
                case plugui::Item::label:
                    if (item.label != nullptr && juce::String (item.label).length() <= 2 && dimmed) // big dim numbers (3x Osc rows)
                    {
                        g.setColour (colour::bg4);
                        g.setFont (font (r.getHeight() * 0.9f, true));
                        g.drawText (item.label, r, juce::Justification::centred, false);
                    }
                    else if (dimmed && r.getHeight() > 30.0f * f) // the plugin's name, big and readable (round 168q2)
                    {
                        g.setColour (themedNow() ? accent.interpolatedWith (juce::Colours::white, 0.55f) : colour::textSecondary);
                        // (round 190zp-a, text-fit gate: "DrumSyn…": smaller, never cut, as the effect editors' name plates)
                        ui::drawFittingText (g, item.label, r, (item.style & plugui::alignLeft) != 0 ? juce::Justification::centredLeft : juce::Justification::centredRight,
                                             font (r.getHeight() * 0.6f, true), r.getHeight() * 0.25f);
                    }
                    else
                    {
                        const auto j = (item.style & plugui::alignLeft) != 0 ? juce::Justification::centredLeft : juce::Justification::centred;
                        const auto box = roomyCaption (item, r, j);
                        const auto brief = briefCaption (item, box);
                        caption (brief.isNotEmpty() ? brief.toRawUTF8() : item.label, box, dimmed, j);
                    }
                    break;
                case plugui::Item::knob: // (a small knob's caption may use some room on both sides, as a fader's does)
                    if ((item.style & plugui::noCaption) == 0)
                    {
                        const auto box = roomyCaption (item, r.withTop (r.getBottom() - 12.0f * f).expanded (juce::jmax (0.0f, 52.0f * f - r.getWidth()) * 0.5f, 0.0f));
                        const auto brief = briefCaption (item, box);
                        caption (brief.isNotEmpty() ? brief.toRawUTF8() : item.label, box, dimmed, juce::Justification::centred);
                    }
                    break;
                case plugui::Item::vslider:
                case plugui::Item::hslider:
                    if ((item.style & plugui::noCaption) == 0)
                    {
                        const auto box = roomyCaption (item, r.withTop (r.getBottom() - 12.0f * f).expanded (16.0f * f, 0.0f));
                        const auto brief = briefCaption (item, box);
                        caption (brief.isNotEmpty() ? brief.toRawUTF8() : item.label, box, dimmed, juce::Justification::centred);
                    }
                    break;
                case plugui::Item::radio:
                    if (k != nullptr)
                    {
                        const auto labels = plugui::optionLabels (item);
                        const auto chosen = plugui::optionAt (item, normalised (*k));
                        const auto optionFont = g.getCurrentFont(); // (round 190zj: a fitted option does not shrink the next ones)
                        for (int o = 0; o < (int) labels.size(); ++o)
                        {
                            const auto cell = optionButton (item, o, (int) labels.size(), optionFont.getHeight());
                            skin::button (g, cell, o == chosen, false, accent, radius::md * f);
                            g.setColour (o == chosen ? skin::litText (accent) : colour::textSecondary);
                            if (item.columns > 0)
                                drawShape (g, cell.reduced (cell.getWidth() * 0.22f, cell.getHeight() * 0.3f), labels[(std::size_t) o]);
                            else // (round 190zj: shrinks to 7 px before any "…")
                            {
                                const auto label = choiceShown190zz (item, labels, o);
                                const auto room = juce::jmin (optionFont.getHeight(), juce::jmax (7.0f, cell.getHeight() * textShare)); // (round 192b: nor higher than the button)
                                const auto h = fittedHeight (label, optionFont.withHeight (room), cell.getWidth(), juce::jmin (room, juce::jmax (7.0f, 7.0f * f)));
                                if (h != optionFont.getHeight())
                                    g.setFont (optionFont.withHeight (h));
                                lynx::textcache::drawFittedText (g, label, cell.toNearestInt(), juce::Justification::centred, 1, 1.0f);
                                if (h != optionFont.getHeight())
                                    g.setFont (optionFont);
                            }
                        }
                    }
                    break;
                case plugui::Item::toggle:
                    if (k != nullptr)
                    {
                        const auto on = normalised (*k) >= 0.5f;
                        if ((item.style & plugui::boxed) != 0)
                        {
                            const auto keyFont = font (juce::jmax (8.0f, 11.0f * f), true);
                            const auto box = buttonIn (r, keyFont.getHeight());
                            skin::button (g, box, on, false, accent, radius::md * f);
                            g.setColour (on ? skin::litText (accent) : colour::textSecondary);
                            const auto keyText = item.label != nullptr ? juce::String (item.label) : juce::String();
                            const auto room = juce::jmin (keyFont.getHeight(), juce::jmax (7.0f, box.getHeight() * textShare)); // (round 192b: nor higher than the button)
                            const auto h = fittedHeight (keyText, keyFont.withHeight (room), box.getWidth(), juce::jmin (room, juce::jmax (7.0f, 7.0f * f))); // (round 190zj: whole, 7 px floor)
                            if (h == keyFont.getHeight())
                            {
                                g.setFont (keyFont);
                                g.drawText (keyText, box, juce::Justification::centred, false); // (as before)
                            }
                            else
                            {
                                g.setFont (keyFont.withHeight (h));
                                lynx::textcache::drawFittedText (g, keyText, box.toNearestInt(), juce::Justification::centred, 1, 1.0f);
                                g.setFont (keyFont); // (as before, for the items after it)
                            }
                        }
                        else
                        {
                            const auto dot = juce::Rectangle<float> (10.0f * f, 10.0f * f).withCentre ({ r.getX() + 6.0f * f, r.getCentreY() });
                            if (on && ! quiet)
                            {
                                g.setColour (accent.withAlpha (theme::alpha::fill));
                                g.fillEllipse (dot.expanded (3.0f * f));
                            }
                            g.setColour (on ? accent.withMultipliedAlpha (quiet ? theme::colour::disabledAlpha : 1.0f) : juce::Colour (0xff0b0c0f));
                            g.fillEllipse (dot);
                            g.setColour (juce::Colours::white.withAlpha (on ? 0.4f : 0.08f));
                            g.drawEllipse (dot.reduced (0.5f), 1.0f);
                            const auto box = roomyCaption (item, r.withTrimmedLeft (14.0f * f), juce::Justification::centredLeft);
                            const auto brief = briefCaption (item, box); // (round 192c: the language's short form here too)
                            caption (brief.isNotEmpty() ? brief.toRawUTF8() : item.label, box, quiet, juce::Justification::centredLeft);
                        }
                    }
                    break;
                case plugui::Item::stepper:
                    if (k != nullptr)
                    {
                        auto box = r;
                        if (item.label != nullptr)
                        {
                            // (round 190zx, text-fit gate: Drumaxx's "RETR..." over its 20 px stepper: the short form, as knobs)
                            const auto room = roomyCaption (item, box.removeFromTop (12.0f * f));
                            const auto brief = briefCaption (item, room);
                            caption (brief.isNotEmpty() ? brief.toRawUTF8() : item.label, room, false, juce::Justification::centred);
                        }
                        skin::valuePlate (g, box, radius::sm * f);
                        g.setColour (colour::textPrimary);
                        g.setFont (font (juce::jmax (9.0f, 12.0f * f), true));
                        // oversampling orders read as FL shows them (0 → 1x … 3 → 8x)
                        // a Transistor Bass step's note reads as a note name (60 = C5, FL's naming; round 168q2)
                        static const char* const noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
                        const auto whole = (int) std::lround (k->getValue());
                        const auto* units = unitParam (*k); // (round 169h: a 0…1 number box in whole units)
                        const auto text = units != nullptr ? juce::String (units->unitString (units->unitOf ((float) k->getValue())))
                                        : juce::String (item.param).containsIgnoreCase ("oversampling") ? juce::String (1 << juce::jlimit (0, 8, (int) k->getValue())) + "x"
                                        : juce::String (item.param).endsWith (" note") ? juce::String (noteNames[((whole % 12) + 12) % 12]) + juce::String (whole / 12)
                                        // Transistor Bass's PROGRAM reads as its key, SEQUENCE and PATCH count from 1 (FL's wheels; round 190mc)
                                        : transistorBass && juce::String (item.param) == "Program" ? juce::String (noteNames[((whole % 12) + 12) % 12]) + juce::String (whole / 12)
                                        : transistorBass && (juce::String (item.param) == "Sequence number" || juce::String (item.param) == "Patch number") ? juce::String (whole + 1)
                                                                                       : juce::String (whole);
                        lynx::textcache::drawFittedText (g, text, box.withTrimmedRight (8.0f * f).toNearestInt(), juce::Justification::centred, 1, 1.0f);
                        g.setColour (colour::textSecondary);
                        g.drawText (juce::String::fromUTF8 ("\xe2\x96\xb4"), box.withTrimmedLeft (box.getWidth() - 10.0f * f).withHeight (box.getHeight() * 0.5f), juce::Justification::centred, false);
                        g.drawText (juce::String::fromUTF8 ("\xe2\x96\xbe"), box.withTrimmedLeft (box.getWidth() - 10.0f * f).withTrimmedTop (box.getHeight() * 0.5f), juce::Justification::centred, false);
                    }
                    break;
                case plugui::Item::display:
                    if (! (based && inBase (item))) // (round 190zy-A: else the base picture has the well)
                        skin::well (g, r, radius::md * f);
                    // (round 190zy-A: samePaints paints the content too: BeepMap's picture takes its opacity from the colour
                    // the well leaves in the Graphics, so a skipped well changes it and the check refuses the base there)
                    // round 168q: BeepMap's bitmap, its file row, the Granulizer's sample and grains, Transistor Bass's
                    // program and sequence
                    if (juce::String (item.display) == "drumhit") // round 190sy
                        paintDrumHit (g, r, f);
                    if (juce::String (item.display) == "beepmapimage")
                        paintBeepMapImage (g, r.reduced (3.0f * f));
                    if (juce::String (item.display) == "beepmapfile")
                        paintBeepMapFile (g, r, f);
                    if (juce::String (item.display) == "granulizerwave")
                        paintGranulizerWave (g, r.reduced (4.0f * f), f);
                    if (juce::String (item.display) == "granulizergrains")
                        paintGranulizerGrains (g, r.reduced (5.0f * f), f);
                    if (juce::String (item.display) == "tbprogram")
                        paintTransistorBass (g, r, f);
                    if (juce::String (item.display) == "tbsteps")
                        paintTransistorBassSteps (g, r, f);
                    if (juce::String (item.display) == "tbseqtools")
                        paintTransistorBassTools (g, r, f);
                    if (juce::String (item.display).startsWith ("tbseqmidi"))
                        paintTransistorBassMidi (g, juce::String (item.display), r, f);
                    if (juce::String (item.display).startsWith ("tbrow"))
                        paintTransistorBassRow (g, juce::String (item.display), r, f);
                    if (juce::String (item.display) == "xy")
                        if (auto* kx = knobFor (item.param); kx != nullptr)
                            if (auto* ky = knobFor (item.param2); ky != nullptr)
                            {
                                // FL's Ogun pad (TQuickXYZ, round 169h shots fl-ogun-*.png): a 4 × 4 grid and a small ring
                                // whose centre is the value, drawn clipped to the pad — at X = 0 only its inner half shows
                                const juce::Graphics::ScopedSaveState clip (g);
                                g.reduceClipRegion (r.toNearestInt());
                                for (int k = 1; k < 4; ++k)
                                {
                                    g.setColour (k == 2 ? colour::gridBar : colour::gridBeat);
                                    g.drawVerticalLine ((int) (r.getX() + r.getWidth() * (float) k / 4.0f), r.getY(), r.getBottom());
                                    g.drawHorizontalLine ((int) (r.getY() + r.getHeight() * (float) k / 4.0f), r.getX(), r.getRight());
                                }
                                const juce::Point<float> pt { r.getX() + r.getWidth() * normalised (*kx), r.getBottom() - r.getHeight() * normalised (*ky) };
                                g.setColour (accent);
                                g.drawEllipse (juce::Rectangle<float> (10.0f * f, 10.0f * f).withCentre (pt), juce::jmax (1.5f, 1.5f * f));
                            }
                    if (juce::String (item.display) == "toxicwave" && item.param != nullptr) // round 168n: the wave's cycle
                    {
                        const juce::String name (item.param);
                        const auto n = name.fromFirstOccurrenceOf (" ", false, false).getIntValue();
                        const auto slot = name.startsWith ("LFO") ? 5 + n : n - 1;
                        const auto inner = r.reduced (5.0f * f, 6.0f * f);
                        const auto& shape = toxicWaveShapeCached (def, slot);
                        if (shape.empty())
                        {
                            g.setColour (colour::textSecondary);
                            g.setFont (font (juce::jmax (8.0f, 9.5f * f)));
                            g.drawFittedText (tr ("Needs FL Studio's files"), inner.toNearestInt(), juce::Justification::centred, 2, 1.0f);
                        }
                        else
                        {
                            g.setColour (colour::gridBeat);
                            g.drawHorizontalLine ((int) inner.getCentreY(), inner.getX(), inner.getRight());
                            juce::Path wave;
                            for (int i = 0; i < (int) shape.size(); ++i)
                            {
                                const juce::Point<float> pt { inner.getX() + inner.getWidth() * (float) i / (float) (shape.size() - 1),
                                                              inner.getCentreY() - inner.getHeight() * 0.5f * shape[(std::size_t) i] };
                                if (i == 0)
                                    wave.startNewSubPath (pt);
                                else
                                    wave.lineTo (pt);
                            }
                            // (round 192b: inside the display; a sharp corner's point drew a faint line across the page)
                            const juce::Graphics::ScopedSaveState clip (g);
                            g.reduceClipRegion (r.toNearestInt());
                            g.setColour (accent.withAlpha (theme::alpha::tint));
                            g.strokePath (wave, juce::PathStrokeType (3.0f * f));
                            g.setColour (accent.brighter (0.3f));
                            g.strokePath (wave, juce::PathStrokeType (1.3f * f));
                        }
                    }
                    paintDrumDisplay (g, item, r, def, f);
                    // round 168o: the envelopes of the synth group's pages, drawn from their knobs (attack, decay, sustain, release;
                    // a missing stage is skipped, a missing sustain is the level the decay falls to: none)
                    {
                        struct Env
                        {
                            const char* id;
                            const char* a;
                            const char* d;
                            const char* s;
                            const char* r;
                            const char* start; // a modulator's initial level (DX10)
                        };
                        static const Env envs[] = {
                            { "dx10amp", "Attack", "Decay", nullptr, "Release", nullptr },
                            { "dx10mod1", nullptr, "Mod 1 time", "Mod 1 sustain", "Mod 1 release", "Mod 1 init" },
                            { "dx10mod2", nullptr, "Mod 2 time", "Mod 2 sustain", "Mod 2 release", "Mod 2 init" },
                            { "simamp", "Attack", "Decay", "Sustain", "Release", nullptr },
                            { "simfilt", "Filter attack", "Filter decay", "Filter sustain", "Filter release", nullptr },
                            { "ministenv", "Attack", "Decay", "Sustain", "Release", nullptr },
                        };
                        for (const auto& e : envs)
                            if (juce::String (item.display) == e.id)
                            {
                                const auto value = [&] (const char* name, float otherwise) {
                                    auto* kn = name != nullptr ? knobFor (name) : nullptr;
                                    return kn != nullptr ? juce::jlimit (0.0f, 1.0f, normalised (*kn)) : otherwise;
                                };
                                const auto inner = r.reduced (5.0f * f, 5.0f * f);
                                const auto a = value (e.a, 0.0f), d = value (e.d, 0.5f), su = value (e.s, 0.0f), rl = value (e.r, 0.3f);
                                const auto peak = e.start != nullptr ? value (e.start, 1.0f) : 1.0f;
                                const auto unit = inner.getWidth() / 4.0f;
                                const auto y = [&] (float level) { return inner.getBottom() - inner.getHeight() * level; };
                                juce::Path env;
                                auto x = inner.getX();
                                env.startNewSubPath (x, y (e.start != nullptr ? peak : 0.0f));
                                x += unit * a;
                                env.lineTo (x, y (peak));
                                // DX10's amp decay ≥ 0.98 holds the note
                                const auto hold = e.s != nullptr ? su : (d >= 0.98f ? peak : 0.0f);
                                x += unit * (0.15f + 0.85f * d);
                                env.lineTo (x, y (hold));
                                env.lineTo (inner.getRight() - unit * (0.15f + 0.85f * rl), y (hold));
                                env.lineTo (inner.getRight(), y (0.0f));
                                g.setColour (colour::gridBeat);
                                g.drawHorizontalLine ((int) inner.getBottom(), inner.getX(), inner.getRight());
                                g.setColour (accent.withAlpha (theme::alpha::tint));
                                g.strokePath (env, juce::PathStrokeType (3.0f * f));
                                g.setColour (accent.brighter (0.3f));
                                g.strokePath (env, juce::PathStrokeType (1.3f * f));
                            }
                    }
                    if (juce::String (item.display) == "gmswaves") // round 168o: GMS's waves are read from FL Studio's folder
                    {
                        g.setColour (colour::textSecondary);
                        g.setFont (font (juce::jmax (8.0f, 9.5f * f)));
                        const auto text = def.samplePath.empty() ? tr ("Needs FL Studio's files")
                                                                 : juce::File (lynx::utf8text::toJuce (def.samplePath)).getFileName();
                        g.drawFittedText (text, r.reduced (6.0f * f).toNearestInt(), juce::Justification::centred, 3, 1.0f);
                    }
                    if (juce::String (item.display) == "flkeysname")
                        if (const auto st = flkeys::parseState (def.pluginState))
                        {
                            g.setColour (colour::textPrimary);
                            g.setFont (font (juce::jmax (9.0f, 11.0f * f)));
                            g.drawFittedText (lynx::utf8text::toJuce (st->wavetable), r.reduced (6.0f * f, 0.0f).toNearestInt(),
                                              juce::Justification::centredLeft, 1, 1.0f);
                        }
                    break;
                default:
                    break;
            }
        }
    }

    // round 168p: the displays of the drum pages (Drumaxx's kit / pads, BassDrum's noise sample, DrumSynth Live's
    // selected patch and its key display)
    static juce::String keyName (int key) { return juce::String (notenames::keyName (key)); }

    juce::Rectangle<float> dslKeyCell (juce::Rectangle<float> r, int key) const
    {
        // the 120 patch keys in 4 rows of 30 (C0 … B9, FL's octave numbers)
        const auto w = r.getWidth() / 30.0f, h = r.getHeight() / 4.0f;
        return { r.getX() + w * (float) (key % 30), r.getY() + h * (float) (key / 30), w, h };
    }

    void paintDrumDisplay (juce::Graphics& g, const plugui::LayoutItem& item, juce::Rectangle<float> r, const ChannelDef& def, float f)
    {
        using namespace theme;
        const juce::String id (item.display);
        auto text = [&] (const juce::String& t, juce::Colour c, juce::Justification j = juce::Justification::centred) {
            g.setColour (c);
            g.setFont (font (juce::jmax (8.0f, juce::jmin (12.0f * f, r.getHeight() * 0.62f))));
            lynx::textcache::drawFittedText (g, t, r.reduced (4.0f * f, 1.0f).toNearestInt(), j, 1, 1.0f);
        };
        if (id == "drumaxxkit")
        {
            const auto name = lynx::utf8text::toJuce (drumaxxKitName (def.pluginState));
            text (name.isEmpty() ? tr ("(no kit name)") : name, colour::textPrimary, juce::Justification::centredLeft);
        }
        else if (id == "drumaxxpad")
        {
            const auto pad = item.steps;
            const auto keyValue = drumaxxParam (def.pluginState, 44 * pad + 4);
            const auto key = std::isfinite (keyValue) ? (int) keyValue : -1;
            skin::button (g, r.reduced (2.0f * f), pad == drumPart, false, accent, radius::md * f);
            g.setColour (pad == drumPart ? skin::litText (accent) : colour::textSecondary);
            g.setFont (font (juce::jmax (8.0f, 10.0f * f), true));
            g.drawFittedText (juce::String (pad + 1) + "\n" + (key >= 0 && key < 128 ? keyName (key) : juce::String()), r.toNearestInt(),
                              juce::Justification::centred, 2, 1.0f);
        }
        else if (id == "drumaxxpadname")
        {
            const auto name = lynx::utf8text::toJuce (drumaxxPadName (def.pluginState, item.steps));
            text (name.isEmpty() ? tr ("Pad {0}", { juce::String (item.steps + 1) }) : name, item.steps == drumPart ? accent.brighter (0.4f) : colour::textSecondary,
                  juce::Justification::centredLeft);
        }
        else if (id == "bassdrumnoise")
        {
            if (! bassDrumStateUsable (def.pluginState) || def.samplePath.empty())
                text (tr ("Needs FL Studio's files"), colour::textSecondary);
            else
            {
                const auto name = lynx::utf8text::toJuce (bassDrumNoiseName (def.pluginState));
                text (name.isEmpty() ? tr ("(no noise sample)") : name, colour::textPrimary, juce::Justification::centredLeft);
            }
        }
        else if (id == "dslpatch")
            text (keyName (drumPart) + "  (" + juce::String (drumPart) + ")", colour::textPrimary);
        else if (id == "dslsend" || id == "dslmorph")
        {
            const auto slot = drumSynthKeyToSlot (drumPart);
            const auto at = drumSynthPatchParams * slot + (id == "dslsend" ? 34 : 36);
            const auto v = slot >= 0 && at < (int) def.modelParams.size() ? (int) std::lround (def.modelParams[(std::size_t) at]) : -1;
            text (id == "dslsend" ? (v < 0 ? juce::String ("-") : juce::String (v)) : (v < 0 || v > 119 ? tr ("(none)") : keyName (v)), colour::textPrimary);
        }
        else if (id == "dslkeys")
        {
            const auto inner = r.reduced (3.0f * f);
            for (int key = 0; key < drumSynthPatches; ++key)
            {
                const auto cell = dslKeyCell (inner, key).reduced (0.5f * f);
                const auto slot = drumSynthKeyToSlot (key);
                const auto level = (std::size_t) (drumSynthPatchParams * slot) < def.modelParams.size() ? def.modelParams[(std::size_t) (drumSynthPatchParams * slot)] : 0.0f;
                static constexpr bool blackKey[12] = { false, true, false, true, false, false, true, false, true, false, true, false };
                const auto black = blackKey[key % 12];
                g.setColour (key == drumPart ? accent.get() : level > 0.0f ? accent.withAlpha (theme::alpha::fill) : black ? colour::bg1 : colour::bg4);
                g.fillRect (cell);
                if (key % 12 == 0)
                {
                    g.setColour (key == drumPart ? colour::onAccent : colour::textSecondary);
                    g.setFont (font (juce::jmax (6.5f, juce::jmin (8.0f * f, cell.getHeight() * 0.6f))));
                    g.drawText (juce::String (key / 12), cell, juce::Justification::centred, false);
                }
            }
        }
    }

    // a click on a pad button / the key display selects the part the knobs edit; true when handled
    bool clickDrumDisplay (const plugui::LayoutItem& item, juce::Point<float> at)
    {
        if (item.type != plugui::Item::display || item.display == nullptr || ! layoutRect (item).contains (at) || ! conditionHolds (item))
            return false;
        const juce::String id (item.display);
        if (drumaxx && (id == "drumaxxpad" || id == "drumaxxpadname"))
        {
            selectPart (item.steps);
            return true;
        }
        if (lynxDrum && id == "drumhit") // round 190sy: the hit pad plays the drum (heard and recorded as a played note)
        {
            if (ref.index >= 0 && ! hitHeld)
            {
                engine.sendGuiNote (ref.index, 60, 100.0f / 127.0f, true);
                hitHeld = true;
            }
            return true;
        }
        if (drumsynth && id == "dslkeys")
        {
            const auto inner = layoutRect (item).reduced (3.0f * layoutFactor());
            for (int key = 0; key < drumSynthPatches; ++key)
                if (dslKeyCell (inner, key).contains (at))
                {
                    selectPart (key);
                    return true;
                }
        }
        return false;
    }

    void resizeLayout()
    {
        for (auto& k : knobs)
        {
            const auto* item = itemFor (k->getName());
            if (item == nullptr) // (hidden knobs too: another page's knobs keep their place for when the page shows)
                continue;
            auto r = layoutRect (*item);
            if ((item->type == plugui::Item::vslider || item->type == plugui::Item::hslider) && (item->style & plugui::noCaption) == 0 && item->label != nullptr)
                r.removeFromBottom (13.0f * layoutFactor());
            if (item->type == plugui::Item::knob)
            {
                if ((item->style & plugui::noCaption) == 0)
                    r.removeFromBottom (14.0f * layoutFactor());
                const auto d = juce::jmin (r.getWidth(), r.getHeight());
                r = r.withSizeKeepingCentre (d, d).withY (r.getY());
            }
            k->setBounds (r.toNearestInt());
        }
    }

    // a stepper's number moves one unit (the engine's own units for a 0…1 number box, round 169h)
    const EngineParam* unitParam (const juce::Slider& k) const
    {
        const auto* p = modelparams::findByName (instrumentKind, k.getName().toStdString());
        return p != nullptr && p->hasUnits() ? p : nullptr;
    }
    void stepBy (juce::Slider& k, int delta)
    {
        if (const auto* p = unitParam (k))
            k.setValue (p->rawOfUnit (p->unitOf ((float) k.getValue()) + delta), juce::sendNotificationSync);
        else
            k.setValue (k.getValue() + delta, juce::sendNotificationSync);
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (layout != nullptr && wheel.deltaY != 0.0f)
            for (const auto& item : layout->items)
                if (item.type == plugui::Item::stepper && layoutRect (item).contains (e.position) && conditionHolds (item))
                    if (auto* k = knobFor (item.param))
                    {
                        stepBy (*k, wheel.deltaY > 0.0f ? 1 : -1);
                        repaint();
                        return;
                    }
        if (braid && layout != nullptr && wheel.deltaY != 0.0f) // round 192c: its switches and lists were knobs, which follow the wheel
            for (const auto& item : layout->items)
                if ((item.type == plugui::Item::toggle || item.type == plugui::Item::menu) && layoutRect (item).contains (e.position))
                    if (auto* k = knobFor (item.param))
                    {
                        const auto range = k->getMaximum() - k->getMinimum();
                        setDrawn (*k, juce::jlimit (0.0f, 1.0f, normalised (*k) + (float) ((wheel.deltaY > 0.0f ? 1.0 : -1.0) / range)));
                        return;
                    }
        juce::Component::mouseWheelMove (e, wheel);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (stepperDrag != nullptr)
        {
            if (auto* k = knobFor (stepperDrag->param))
            {
                const auto pixels = 6.0f * layoutFactor();
                const auto units = (int) ((stepperDragY - e.position.y) / pixels);
                if (units != stepperDragged)
                {
                    stepBy (*k, units - stepperDragged);
                    stepperDragged = units;
                    repaint();
                }
            }
            return;
        }
        if (xyItem == nullptr)
            return;
        const auto r = layoutRect (*xyItem);
        if (auto* kx = knobFor (xyItem->param))
            setNormalised (*kx, juce::jlimit (0.0f, 1.0f, (e.position.x - r.getX()) / r.getWidth()));
        if (auto* ky = knobFor (xyItem->param2))
            setNormalised (*ky, juce::jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight()));
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        xyItem = nullptr;
        stepperDrag = nullptr;
        releaseHit();
    }

    // round 190sy: the note of the hit pad ends with the click (a drum plays its decay anyway)
    void releaseHit()
    {
        if (! hitHeld)
            return;
        hitHeld = false;
        if (ref.index >= 0)
            engine.sendGuiNote (ref.index, 60, 0.0f, false);
    }

    // round 190sy: the hit pad's light follows the channel's hits (the Channel rack's activity light: song, pattern,
    // keyboard, MIDI and the pad itself); only the pad repaints, and only when its shade changes
    void updateHitLight()
    {
        if (! lynxDrum || ref.index < 0 || layout == nullptr)
            return;
        const auto before = activity::shade (hitLight.level);
        const auto keys = engine.soundingKeys (ref.index);
        activity::step (hitLight, engine.noteStrikes (ref.index), (keys[0] | keys[1]) != 0, ui::motion::enabled());
        if (activity::shade (hitLight.level) != before)
            for (const auto& item : layout->items)
                if (item.type == plugui::Item::display && item.display != nullptr && juce::String (item.display) == "drumhit")
                    repaint (layoutRect (item).expanded (2.0f).toNearestInt());
    }

    void paintDrumHit (juce::Graphics& g, juce::Rectangle<float> r, float f)
    {
        const auto pad = r.reduced (4.0f * f);
        const auto lit = juce::jlimit (0.0f, 1.0f, hitLight.level);
        g.setColour (theme::colour::bg3.interpolatedWith (theme::colour::accent, 0.85f * lit));
        g.fillRoundedRectangle (pad, theme::radius::sm * f);
        g.setColour (lit > 0.0f ? theme::colour::accent.brighter (0.3f * lit) : theme::colour::border);
        g.drawRoundedRectangle (pad, theme::radius::sm * f, juce::jmax (1.0f, f));
        // a play mark in the middle (the pad plays the drum)
        const auto c = pad.getCentre();
        const auto h = juce::jmin (pad.getWidth(), pad.getHeight()) * 0.28f;
        juce::Path mark;
        mark.addTriangle (c.x - h * 0.45f, c.y - h * 0.55f, c.x - h * 0.45f, c.y + h * 0.55f, c.x + h * 0.6f, c.y);
        g.setColour (lit > 0.4f ? theme::colour::onAccent : theme::colour::textSecondary);
        g.fillPath (mark);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (layout == nullptr)
            return;
        for (const auto& item : layout->items) // round 168p: Drumaxx's pads, DrumSynth Live's keys
            if (clickDrumDisplay (item, e.position))
                return;
        for (const auto& item : layout->items) // the page switches first (they edit no parameter)
            if (item.type == plugui::Item::tabs && (item.style & plugui::pageTabs) != 0 && layoutRect (item).contains (e.position) && conditionHolds (item))
            {
                const auto count = (int) plugui::optionLabels (item).size();
                for (int o = 0; o < count; ++o)
                    if (tabCell (item, o, count).contains (e.position))
                        showPage (o);
                return;
            }
        for (const auto& item : layout->items) // round 190mc: Transistor Bass's name fields and READ / WRITE
            if (item.type == plugui::Item::display && juce::String (item.display).startsWith ("tbrow") && layoutRect (item).contains (e.position))
            {
                transistorBassRowClick (juce::String (item.display), layoutRect (item), e);
                return;
            }
        for (const auto& item : layout->items) // round 168q2: Transistor Bass's CLEAR / octave up / octave down
            if (item.type == plugui::Item::display && juce::String (item.display) == "tbseqtools" && layoutRect (item).contains (e.position))
            {
                if (const auto button = transistorBassToolButton (item, e.position); button >= 0)
                    transistorBassToolAction (button);
                return;
            }
        for (const auto& item : layout->items) // round 190nr: Transistor Bass's Copy as MIDI / Export MIDI...
            if (item.type == plugui::Item::display && juce::String (item.display).startsWith ("tbseqmidi") && layoutRect (item).contains (e.position))
            {
                juce::String (item.display) == "tbseqmidicopy" ? transistorBassCopyMidi() : transistorBassExportMidi();
                return;
            }
        for (const auto& item : layout->items) // round 168q: BeepMap's Open / Paste
            if (item.type == plugui::Item::display && juce::String (item.display) == "beepmapfile" && layoutRect (item).contains (e.position))
            {
                if (const auto button = beepMapFileButton (item, e.position); button >= 0)
                    beepMapAction (button);
                return;
            }
        for (const auto& item : layout->items)
        {
            auto* k = knobFor (item.param);
            if (k == nullptr || ! layoutRect (item).contains (e.position) || ! conditionHolds (item)
                || item.type == plugui::Item::knob || item.type == plugui::Item::vslider || item.type == plugui::Item::hslider
                || item.type == plugui::Item::section || item.type == plugui::Item::label)
                continue;
            if (e.mods.isPopupMenu() && transistorBass && (k->getName() == "Sequence number" || k->getName() == "Patch number"))
            {
                showTransistorBassList (k->getName() == "Patch number", *k); // (FL: right-click the number to browse; round 190mc)
                return;
            }
            if (e.mods.isPopupMenu() && ref.index >= 0 && modelTable != nullptr) // a switch / tabs: FL's parameter menu
            {
                if (const auto* p = modelparams::findByName (instrumentKind, k->getName().toStdString()))
                    ui::showSliderMenu (*k, &engine, AutomationTarget { AutomationTargetKind::channelParam, ref.index, 0, p->index });
                return;
            }
            if (item.type == plugui::Item::menu)
            {
                const auto labels = plugui::optionLabels (item);
                const auto chosen = plugui::optionAt (item, normalised (*k));
                juce::PopupMenu menu;
                for (int o = 0; o < (int) labels.size(); ++o)
                    menu.addItem (choiceShown190zz (item, labels, o), true, o == chosen,
                                  [safe = juce::Component::SafePointer<ModelPanel> (this), name = k->getName(), value = plugui::optionValue (item, o)] {
                                      if (safe == nullptr)
                                          return;
                                      if (auto* knob = safe->knobFor (name.toRawUTF8()))
                                          safe->setDrawn (*knob, value);
                                      safe->repaint();
                                  });
                menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (layoutRect (item).toNearestInt())));
                return;
            }
            if (item.type == plugui::Item::tabs)
            {
                const auto count = (int) plugui::optionLabels (item).size();
                for (int o = 0; o < count; ++o)
                    if (tabCell (item, o, count).contains (e.position))
                        setNormalised (*k, plugui::optionValue (item, o));
                repaint();
                return;
            }
            if (item.type == plugui::Item::display && juce::String (item.display) == "xy")
            {
                xyItem = &item;
                mouseDrag (e);
                return;
            }
            if (item.type == plugui::Item::stepper)
            {
                const auto r = layoutRect (item);
                const auto up = e.position.y < r.getY() + (item.label != nullptr ? 12.0f * layoutFactor() : 0.0f) + (r.getHeight() - (item.label != nullptr ? 12.0f * layoutFactor() : 0.0f)) * 0.5f;
                stepBy (*k, up ? 1 : -1);
                stepperDrag = &item; // (round 169h) a vertical drag moves the number too
                stepperDragY = e.position.y;
                stepperDragged = 0;
            }
            else if (item.type == plugui::Item::toggle)
                setDrawn (*k, normalised (*k) >= 0.5f ? 0.0f : 1.0f);
            else if (item.type == plugui::Item::radio)
            {
                const auto count = (int) plugui::optionLabels (item).size();
                for (int o = 0; o < count; ++o)
                    if (optionCell (item, o, count).contains (e.position))
                        setNormalised (*k, plugui::optionValue (item, o));
            }
            repaint();
            return;
        }
    }

    void paint (juce::Graphics& g) override
    {
        if (sawPage != nullptr) // round 190zv-C1: FLM's SuperSaw page paints itself; its edge in FLM's darkest grey
        {
            g.fillAll (juce::Colour (0xff21272b));
            return;
        }
        // round 190zy-A: the background, the canvas and the sections from the base picture (paintBase), else as before
        based = layout != nullptr && paintBase (g);
        if (! based)
        {
            g.fillAll (theme::colour::bg2);
            if (layout != nullptr) // a plugin page in FL's arrangement: the plugin skin's canvas (round 170j: the art's when Themed)
            {
                const skin::StyleScope styleScope (themedNow() ? skin::Style::themed : skin::style(), pageArt);
                skin::canvas (g, getLocalBounds().toFloat(), panelAccent());
            }
        }
        g.setColour (theme::colour::textPrimary);
        g.setFont (theme::font (layout != nullptr ? theme::type::body : theme::type::title));
        if (! engineFilesMissing && layout == nullptr) // (round 190in, FW-6: a designed page shows it as its tooltip)
            g.drawFittedText (shownDescription(), descriptionArea(), juce::Justification::centredLeft, layout != nullptr ? 1 : 2, 1.0f);
        if (engineFilesMissing) // round 168q: an engine that runs FL's own DLL / data file, which this computer lacks
        {
            const auto band = juce::Rectangle<float> (8.0f, 5.0f, (float) getWidth() - 16.0f, 22.0f);
            g.setColour (accent.withAlpha (theme::alpha::wash));
            g.fillRoundedRectangle (band, 4.0f);
            g.setColour (theme::colour::textPrimary);
            g.setFont (theme::font (theme::type::small));
            g.drawFittedText (dataSource == natives::DataSource::ownForFl
                                  ? tr ("FL Studio's data for this plugin is not on this computer: LYNX SHARE's own set plays instead, so it may sound different (the project is not changed).")
                                  : tr ("Needs FL Studio's files: the engine file was not found, so the channel stays silent (its settings are kept)."),
                              band.reduced (6.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, 1, 1.0f);
        }
        if (layout != nullptr)
        {
            paintLayout (g);
            return;
        }
        const auto nameFont = theme::font (theme::type::small);
        g.setFont (nameFont);
        for (const auto& k : knobs) // (round 190zj: a long name shrinks to 7 px before any "…", Pocket SuperSaw's "Osc unison detune")
        {
            const auto area = k->getBounds().withHeight (14).translated (0, -14);
            if (const auto h = fittedHeight (k->getName(), nameFont, (float) area.getWidth(), 7.0f); h == nameFont.getHeight())
                g.drawText (k->getName(), area, juce::Justification::centred); // (as before)
            else
            {
                g.setFont (nameFont.withHeight (h));
                lynx::textcache::drawFittedText (g, k->getName(), area, juce::Justification::centred, 1, 1.0f);
                g.setFont (nameFont);
            }
        }
    }

    // the engine's description (what it is and where its data comes from)
    juce::String description() const
    {
        if (plugui::hostedElsewhere)
            return lynx::utf8text::toJuce (hostedName);
        if (dataSource == natives::DataSource::own || dataSource == natives::DataSource::ownForFl) // (round 190rh)
            if (const auto* def = ref.get (engine))
                if (const auto* e = natives::instrumentEngine (def->instrument))
                    return tr ("{0} — FL's engine on LYNX SHARE's own data set", { lynx::utf8text::toJuce (e->name) });
        return drumsynth ? tr ("DrumSynth Live — FL's engine, patch on key {0}", { juce::String (editorKey) })
                               + (wavesFound ? tr (" (next hit; recorded waves from your FL installation)")
                                             : tr (" (next hit; silent: install FL Studio for its recorded waves)"))
               : harmless ? tr ("Harmless — FL's additive engine with its effects rack")
               : harmor ? tr ("Harmor — FL's additive engine with its effects rack")
               : gms ? tr ("GMS — FL's engine (waves read from your FL installation)")
               : morphine ? tr ("Morphine — FL's additive engine (new settings restart the voices)")
               : transistorBass && transistorBassMobile ? tr ("Transistor Bass — FL Studio Mobile's build of the engine")
               : transistorBass ? tr ("Transistor Bass — FL's engine with its sequencer and effects (oscillator cycles read from your FL installation)")
               : autogun ? tr ("Autogun — FL's engine with its effects and Magic Dust (SG.dat read from your FL installation)")
               : ogun ? tr ("Ogun — FL's engine with its effects (Seed 2 Random is a fixed draw per channel)")
               : poizone ? tr ("PoiZone — FL's engine with its gate, chorus, delay and arpeggiator (new settings restart the voices)")
               : miniSynth ? tr ("MiniSynth — FL's engine with its effects (wave tables read from your FL installation)")
               : dx10 ? tr ("Fruity DX10 — FL's FM engine")
               : kepler ? tr ("Kepler — FL's engine (LFO shape and noise read from your FL installation)")
               : keplerExo ? tr ("Kepler Exo — FL's engine with its effects (tables read from your FL installation)")
               : fruitkick ? tr ("Fruit Kick — FL's engine (channel envelopes stepped per tick)")
               : bassdrum ? tr ("BassDrum — FL's engine (table and noise samples read from your FL installation)")
               : toxic ? tr ("Toxic Biohazard — FL's engine with its effects (waves read from your FL installation)")
               : threeOsc ? tr ("3x Osc — FL's engine (custom wave from the channel's sample)")
               : simSynth ? tr ("SimSynth — FL's engine (new settings restart the voices)")
               : wasp ? tr ("Wasp — FL Studio 2026 has no 64-bit Wasp: the channel keeps its settings and stays silent, as in FL")
               : flKeys ? tr ("FL Keys — FL's engine (wavetable read from your FL installation)")
               : plucked ? tr ("Plucked! — FL's plucked-string engine")
               : beepMap ? tr ("BeepMap — FL's engine (plays the bitmap saved with the channel)")
               : sawer ? tr ("Sawer — FL's engine with its effects (oscillator cycle read from your FL installation)")
               : granulizer ? tr ("Fruity Granulizer — FL's engine on the channel's sample")
               : drumaxx ? tr ("Drumaxx — FL's physical drum engine (pads on their keys; patterns not played)")
               : slayer ? tr ("FL Slayer — FL's engine with its effects, amp and cabinet (picks read from your FL installation; new settings restart the voices)")
               : sytrus ? tr ("Sytrus — FL's engine, main settings (operators, filters and effects keep the saved patch)")
               : pocketSuperSaw ? tr ("Pocket SuperSaw — LYNX's engine for FL Studio Mobile's SuperSaw")
               : braid ? tr ("Braid — LYNX's own synth with two engines (Live's Meld imports onto it)")
               : lynxDrum ? tr ("{0} — LYNX's drum synth (new settings apply to the sounding hit too)", { tr (lynxdrums::drumName (instrumentKind)) })
               : fruityDance ? tr ("Fruity Dance — a visual plugin: it makes no sound, the channel keeps its settings")
               : boobass ? tr ("BooBass — FL's engine, its sound read from your FL installation (knobs: 3-band EQ)")
               : sakura ? tr ("Sakura — physical strings (FL's engine; new parameters apply to the next note)")
                        : tr ("Drumpad — physical drum (FL's engine; new parameters apply to the next hit)");
    }

    // round 172a: a designed page shows only the plugin and what it is; the notes in brackets (data files, what restarts
    // the voices...) are the header's tooltip instead of text on the page
    juce::String shownDescription() const
    {
        const auto full = description();
        if (layout == nullptr)
            return full;
        auto at = full.indexOfChar ('(');
        if (const auto wide = full.indexOfChar ((juce::juce_wchar) 0xff08); wide > 0 && (at < 0 || wide < at)) // a full-width bracket
            at = wide;
        return at > 0 ? full.substring (0, at).trimEnd() : full;
    }

    juce::String getTooltip() override
    {
        if (transistorBass && layout != nullptr) // round 190nr: the MIDI buttons of the sequence
            for (const auto& item : layout->items)
                if (item.type == plugui::Item::display && juce::String (item.display).startsWith ("tbseqmidi")
                    && layoutRect (item).contains (getMouseXYRelative().toFloat()))
                    return juce::String (item.display) == "tbseqmidicopy"
                               ? trKeys ("Copies the sequence as notes, with its gate lengths, slides and accents: {0} pastes them in the Piano roll", { ui::keytext::action ("pianoRoll.paste") })
                               : tr ("Saves the sequence as a MIDI file, with its gate lengths, slides and accents");
        if (braid && layout != nullptr) // round 192c: the whole name of a switch or list (its caption is the short one)
            for (const auto& item : layout->items)
                if (item.param != nullptr && layoutRect (item).contains (getMouseXYRelative().toFloat()))
                    return lynx::utf8text::toJuce (item.param);
        const auto full = description();
        if ((layout != nullptr || sawPage != nullptr) && ! engineFilesMissing) // round 190in (FW-6): the line left the page; the page says it
            return full;
        if (! engineFilesMissing && descriptionArea().contains (getMouseXYRelative()) && shownDescription() != full)
            return full;
        return {};
    }

    // the engine's one-line description at the top (round 169h: wrapped to a second line above the knob grid, or shrunk a
    // little on a designed page, instead of cut with "…" in a narrow window); clear of the sample button
    // the knob grid's columns: 7; Pocket SuperSaw's 59 knobs in 9 (round 190zj: 920 x 824 instead of 720 x 1090)
    int gridColumns() const noexcept { return pocketSuperSaw ? 9 : 7; }

    juce::Rectangle<int> descriptionArea() const
    {
        const auto right = sampleButton.isVisible() ? getWidth() - 136 : getWidth() - 10;
        return { 10, layout != nullptr ? 6 : 2, juce::jmax (40, right - 10), layout != nullptr ? 20 : 30 }; // (the knob grid's captions start at y 32)
    }

    void resized() override
    {
        if (sawPage != nullptr) // (round 190zv-C1)
        {
            sawPage->setBounds (getLocalBounds().reduced (8));
            return;
        }
        if (sampleButton.isVisible())
            sampleButton.setBounds (getWidth() - 128, 4, 120, 24);
        if (layout != nullptr)
        {
            resizeLayout();
            if (artLayer != nullptr)
            {
                artLayer->setBounds (getLocalBounds());
                artLayer->setStage (artStage());
                artLayer->toFront (false);
            }
            return;
        }
        const int columns = gridColumns(), w = 96, h = 92;
        for (std::size_t i = 0; i < knobs.size(); ++i)
            knobs[i]->setBounds (12 + (int) (i % columns) * (w + 4), 46 + (int) (i / columns) * (h + 18), w, h);
        if (granulizerModes)
        {
            // FL's KEY TO, TRANSIENTS and TEMPO LOCKED controls, in a row under the knobs
            const auto rows = ((int) knobs.size() + columns - 1) / columns;
            const auto y = 46 + rows * (h + 18) + 4;
            granKeyToLabel.setBounds (12, y, 150, 18);
            granKeyTo.setBounds (12, y + 20, 150, 24);
            granTransientsLabel.setBounds (174, y, 150, 18);
            granTransients.setBounds (174, y + 20, 150, 24);
            granTempoLocked.setBounds (336, y + 20, 140, 24);
            granBeatsLabel.setBounds (488, y, 200, 18);
            granBeats.setBounds (488, y + 20, 200, 24);
        }
    }

    // FL's Granulizer takes a sample dropped on its window (from the Browser or the system) and plays it; before, the
    // drop fell through to the Playlist under the window and made an audio clip (audit 165)
    bool isInterestedInDragSource (const SourceDetails& details) override
    {
        return takesSample() && BrowserComponent::isBrowserDrag (details) && SampleLibrary::isSampleFile (BrowserComponent::draggedFile (details));
    }
    void itemDragEnter (const SourceDetails&) override { setDropHighlight (true); }
    void itemDragExit (const SourceDetails&) override { setDropHighlight (false); }
    void itemDropped (const SourceDetails& details) override
    {
        setDropHighlight (false);
        loadGranulizerSample (BrowserComponent::draggedFile (details));
    }
    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        return takesSample() && files.size() == 1 && SampleLibrary::isSampleFile (juce::File (files[0]));
    }
    void fileDragEnter (const juce::StringArray&, int, int) override { setDropHighlight (true); }
    void fileDragExit (const juce::StringArray&) override { setDropHighlight (false); }
    void filesDropped (const juce::StringArray& files, int, int) override
    {
        setDropHighlight (false);
        loadGranulizerSample (juce::File (files[0]));
    }
    void paintOverChildren (juce::Graphics& g) override
    {
        if (dropHighlight)
        {
            g.setColour (theme::colour::accent);
            g.drawRect (getLocalBounds(), 2);
        }
    }

private:
    bool takesSample() const
    {
        const auto* c = ref.get (engine);
        return c != nullptr && projectcontents::pluginWindowTakesSample (c->instrument);
    }
    void setDropHighlight (bool on)
    {
        if (dropHighlight != on)
        {
            dropHighlight = on;
            repaint();
        }
    }

    // the Granulizer plays the new sample with the same settings (FL keeps the knobs and the channel's name)
    // --- round 168q: the displays of the group-D pages ---------------------------------------------------------

    const ChannelDef* channelNow() const { return ref.get (engine); }

    // round 190zy-A: Toxic Biohazard's wave cycles (the "toxicwave" displays): toxicWaveShape sums 128 harmonics at 96
    // points and looks FL's DLL up on disk (a file-system call per display and paint): kept per slot until the plugin's
    // state or DLL path changes (the same values)
    struct ToxicWave
    {
        std::vector<std::uint8_t> state;
        std::string path;
        std::vector<float> shape;
        bool made = false;
    };
    std::array<ToxicWave, 8> toxicWaves;
    const std::vector<float>& toxicWaveShapeCached (const ChannelDef& def, int slot)
    {
        static const std::vector<float> none;
        if (slot < 0 || slot >= (int) toxicWaves.size())
            return none;
        auto& w = toxicWaves[(std::size_t) slot];
        if (! w.made || w.state != def.pluginState.vec() || w.path != def.samplePath)
        {
            w.state = def.pluginState.vec();
            w.path = def.samplePath;
            w.shape = toxicWaveShape (def.pluginState, def.samplePath, slot, 96);
            w.made = true;
        }
        return w.shape;
    }

    // BeepMap: the bitmap, stretched to the display (red = left, green = right, as the engine reads it)
    void paintBeepMapImage (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const auto* c = channelNow();
        const auto pic = c != nullptr ? beepMapPicture (c->pluginState) : std::nullopt;
        if (! pic || pic->width <= 0 || pic->height <= 0)
            return;
        if (beepMapCacheState != c->pluginState)
        {
            beepMapCacheState = c->pluginState;
            beepMapCache = juce::Image (juce::Image::RGB, pic->width, pic->height, false);
            for (int y = 0; y < pic->height; ++y)
                for (int x = 0; x < pic->width; ++x)
                {
                    const auto* px = pic->bgr.data() + 3 * ((std::size_t) y * (std::size_t) pic->width + (std::size_t) x);
                    beepMapCache.setPixelAt (x, y, juce::Colour (px[2], px[1], px[0]));
                }
        }
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
        g.drawImage (beepMapCache, r, juce::RectanglePlacement::stretchToFit);
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
    }

    void paintBeepMapFile (juce::Graphics& g, juce::Rectangle<float> r, float f)
    {
        using namespace theme;
        const auto* c = channelNow();
        const auto pic = c != nullptr ? beepMapPicture (c->pluginState) : std::nullopt;
        auto row = r.reduced (4.0f * f);
        const auto w = row.getWidth() / 3.2f;
        const juce::String caps[] = { tr ("Open..."), tr ("Paste") };
        for (int i = 0; i < 2; ++i)
        {
            const auto cell = row.removeFromLeft (w).reduced (2.0f * f, 0.0f);
            skin::button (g, cell, false, false, accent, radius::sm * f);
            g.setColour (colour::textPrimary);
            g.setFont (font (juce::jmax (8.0f, juce::jmin (11.0f * f, cell.getHeight() * 0.5f)), true));
            lynx::textcache::drawFittedText (g, caps[i], cell.toNearestInt(), juce::Justification::centred, 1, 1.0f);
        }
        g.setColour (colour::textSecondary);
        g.setFont (font (juce::jmax (8.0f, 10.0f * f)));
        const auto text = pic ? tr ("{0} × {1} pixels", { juce::String (pic->width), juce::String (pic->height) }) : tr ("No bitmap");
        g.drawFittedText (text, row.reduced (4.0f * f, 0.0f).toNearestInt(), juce::Justification::centredLeft, 2, 1.0f);
    }

    // which button of the BeepMap file row is under `p` (0 open, 1 paste, −1 none)
    int beepMapFileButton (const plugui::LayoutItem& item, juce::Point<float> p) const
    {
        auto row = layoutRect (item).reduced (4.0f * layoutFactor());
        const auto w = row.getWidth() / 3.2f;
        for (int i = 0; i < 2; ++i)
            if (row.removeFromLeft (w).contains (p))
                return i;
        return -1;
    }

    void setBeepMapBitmap (const std::vector<std::uint8_t>& bmp)
    {
        const auto* c = channelNow();
        if (c == nullptr)
            return;
        auto next = beepMapWithBitmap (c->pluginState, bmp);
        if (next.empty())
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, juce::String ("BeepMap"),
                                                    tr ("BeepMap reads uncompressed 24- or 32-bit BMP pictures at least 3 pixels high."));
            return;
        }
        ref.edit (engine, [next = std::move (next)] (ChannelDef& d) { d.pluginState = next; });
        repaint();
    }

    void beepMapAction (int button)
    {
        if (button == 1) // a BMP file path or the file itself copied in the clipboard
        {
            const juce::File file (juce::SystemClipboard::getTextFromClipboard().trim().unquoted());
            juce::MemoryBlock data;
            if (file.existsAsFile() && file.loadFileAsData (data))
                setBeepMapBitmap (std::vector<std::uint8_t> ((const std::uint8_t*) data.getData(), (const std::uint8_t*) data.getData() + data.getSize()));
            else
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, juce::String ("BeepMap"), tr ("Copy a .bmp file's path first, or use Open."));
            return;
        }
        chooser = lynx::ui::makeFileChooser (tr ("Open a bitmap"), juce::File(), "*.bmp");
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safe = juce::Component::SafePointer<ModelPanel> (this)] (const juce::FileChooser& fc) {
                                  juce::MemoryBlock data;
                                  if (safe == nullptr || ! fc.getResult().loadFileAsData (data))
                                      return;
                                  safe->setBeepMapBitmap (std::vector<std::uint8_t> ((const std::uint8_t*) data.getData(),
                                                                                      (const std::uint8_t*) data.getData() + data.getSize()));
                              });
    }

    // Granulizer: the channel's sample (or how to give it one) with the start point
    void paintGranulizerWave (juce::Graphics& g, juce::Rectangle<float> r, float f)
    {
        using namespace theme;
        const auto* c = channelNow();
        const auto path = c != nullptr ? c->samplePath : std::string();
        if (path.empty())
        {
            g.setColour (colour::textSecondary);
            g.setFont (font (juce::jmax (9.0f, 11.0f * f)));
            g.drawFittedText (tr ("Drop a sample here (or on the channel button)"), r.toNearestInt(), juce::Justification::centred, 2, 1.0f);
            return;
        }
        if (path != granulizerPeaksPath)
        {
            granulizerPeaksPath = path;
            granulizerPeaks.clear();
            if (const auto s = engine.getSampleLibrary().load (lynx::utf8text::toJuce (path)))
            {
                // (round 190zo-D: through the accessors: a sample over 30 s is read from the mapped disk cache)
                const auto n = (std::int64_t) s->frames();
                const auto* l = s->leftData();
                const auto* rd = s->rightData();
                const auto stereo = s->isStereo();
                constexpr int columns = 400;
                for (int i = 0; i < columns && n > 0; ++i)
                {
                    float peak = 0.0f;
                    for (auto k = n * i / columns; k < n * (i + 1) / columns; ++k)
                        peak = std::max ({ peak, std::fabs (l[k]), ! stereo ? 0.0f : std::fabs (rd[k]) });
                    granulizerPeaks.push_back (std::min (peak, 1.0f));
                }
            }
        }
        if (granulizerPeaks.empty())
            return;
        const auto mid = r.getCentreY();
        juce::Path wave;
        for (int i = 0; i < (int) granulizerPeaks.size(); ++i)
        {
            const auto x = r.getX() + r.getWidth() * (float) i / (float) (granulizerPeaks.size() - 1);
            wave.addRectangle (x, mid - granulizerPeaks[(std::size_t) i] * r.getHeight() * 0.48f, juce::jmax (1.0f, r.getWidth() / (float) granulizerPeaks.size()),
                               juce::jmax (1.0f, granulizerPeaks[(std::size_t) i] * r.getHeight() * 0.96f));
        }
        g.setColour (accent.withAlpha (theme::alpha::bold));
        g.fillPath (wave);
        if (const auto* k = knobFor ("Sample start"))
        {
            const auto x = r.getX() + r.getWidth() * normalised (*k);
            g.setColour (colour::textPrimary);
            g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        }
        g.setColour (colour::textSecondary);
        g.setFont (font (juce::jmax (8.0f, 9.5f * f)));
        g.drawFittedText (juce::File (lynx::utf8text::toJuce (path)).getFileName(), r.removeFromTop (14.0f * f).toNearestInt(),
                          juce::Justification::topLeft, 1, 1.0f);
    }

    // Granulizer: one grain's envelope (attack, hold, release) and the next grain's start, from the knobs
    void paintGranulizerGrains (juce::Graphics& g, juce::Rectangle<float> r, float)
    {
        using namespace theme;
        const auto* att = knobFor ("Grain attack");
        const auto* hold = knobFor ("Grain hold");
        const auto* spacing = knobFor ("Grain spacing");
        if (att == nullptr || hold == nullptr || spacing == nullptr)
            return;
        const auto a = (float) att->getValue(), h = (float) hold->getValue(), sp = (float) spacing->getValue();
        const auto total = juce::jmax (1.0f, 2.0f * a + h + sp);
        const auto xOf = [&] (float t) { return r.getX() + r.getWidth() * t / total; };
        for (int grain = 0; grain < 2; ++grain)
        {
            const auto t0 = (float) grain * sp;
            juce::Path p;
            p.startNewSubPath (xOf (t0), r.getBottom());
            p.lineTo (xOf (t0 + a), r.getY());
            p.lineTo (xOf (t0 + a + h), r.getY());
            p.lineTo (xOf (t0 + 2.0f * a + h), r.getBottom());
            g.setColour ((grain == 0 ? accent.get() : colour::textSecondary).withAlpha (0.8f));
            g.strokePath (p, juce::PathStrokeType (1.5f));
        }
    }

    // Transistor Bass: the current program and its sequence (16 steps: note, gate, accent, slide)
    void paintTransistorBass (juce::Graphics& g, juce::Rectangle<float> r, float f)
    {
        using namespace theme;
        const auto* c = channelNow();
        const auto prog = c != nullptr ? transistorBassProgram (c->pluginState) : std::nullopt;
        if (! prog)
            return;
        g.setColour (colour::textPrimary);
        g.setFont (font (juce::jmax (9.0f, 11.0f * f), true));
        const auto text = tr ("Program {0}", { juce::String (prog->program + 1) }) + "   "
                        + (prog->sequencer ? tr ("sequencer on") : tr ("sequencer off"))
                        + (prog->transpose != 0 ? "   " + tr ("transpose {0}", { juce::String (prog->transpose) }) : juce::String());
        lynx::textcache::drawFittedText (g, text, r.reduced (6.0f * f, 0.0f).toNearestInt(), juce::Justification::centredLeft, 1, 1.0f);
    }

    // FL's program row (round 190mc, discussion #202; TSynthEditorForm): the sequence's and the patch's names (a click
    // renames, as FL's name fields; a right-click lists the 128 to choose from, as FL's number wheels), their "shared"
    // indicators (lit when more than one program uses it) and READ / WRITE (WRITE lit while the working patch differs
    // from the stored one)
    void paintTransistorBassRow (juce::Graphics& g, const juce::String& which, juce::Rectangle<float> r, float f)
    {
        using namespace theme;
        const auto* bank = transistorBassBankNow();
        if (bank == nullptr)
            return;
        g.setFont (font (juce::jmax (9.0f, 11.0f * f), false));
        if (which == "tbrowseqname" || which == "tbrowpatchname")
        {
            const auto patch = which == "tbrowpatchname";
            const auto& name = patch ? bank->patches[(std::size_t) bank->patch] : bank->sequences[(std::size_t) bank->sequence];
            g.setColour (name.empty() ? colour::textDisabled : colour::textPrimary);
            g.drawFittedText (name.empty() ? tr ("(no name)") : lynx::utf8text::toJuce (name), r.reduced (5.0f * f, 0.0f).withTrimmedRight (10.0f * f).toNearestInt(),
                              juce::Justification::centredLeft, 1, 1.0f);
            // FL's share glyph at the field's right end (three linked dots: "used by other programs" sits next to it)
            const auto c = juce::Point<float> (r.getRight() - 7.0f * f, r.getCentreY());
            const juce::Point<float> dots[] { { c.x - 2.5f * f, c.y }, { c.x + 2.5f * f, c.y - 3.5f * f }, { c.x + 2.5f * f, c.y + 3.5f * f } };
            g.setColour (colour::textSecondary);
            g.drawLine ({ dots[0], dots[1] }, 0.9f * f);
            g.drawLine ({ dots[0], dots[2] }, 0.9f * f);
            for (const auto& d : dots)
                g.fillEllipse (juce::Rectangle<float> (2.6f * f, 2.6f * f).withCentre (d));
        }
        else if (which == "tbrowseqshared" || which == "tbrowpatchshared")
        {
            const auto users = which == "tbrowpatchshared" ? bank->patchUsers[(std::size_t) bank->patch] : bank->sequenceUsers[(std::size_t) bank->sequence];
            const auto lit = users > 1;
            const auto bar = r.reduced (2.0f * f, 3.0f * f);
            g.setColour (lit ? accent.get() : colour::bg4);
            g.fillRoundedRectangle (bar, radius::sm * f);
        }
        else if (which == "tbrowreadwrite")
        {
            for (int i = 0; i < 2; ++i)
            {
                const auto cell = transistorBassRowButton (r, i);
                skin::button (g, cell, i == 1 && bank->edited, false, accent, radius::sm * f);
                g.setColour (i == 1 && bank->edited ? skin::litText (accent) : colour::textPrimary);
                g.setFont (font (juce::jmax (8.0f, 10.0f * f), true));
                lynx::textcache::drawFittedText (g, (i == 0 ? tr ("Read") : tr ("Write")).toUpperCase(), cell.toNearestInt(), juce::Justification::centred, 1, 1.0f); // (FL: READ / WRITE)
            }
        }
    }

    // the page's five row parts read one parse of the state per change, not one each per paint (round 190mc)
    const TransistorBassBank* transistorBassBankNow()
    {
        const auto* c = channelNow();
        if (c == nullptr)
            return nullptr;
        if (c->pluginState != bankState)
        {
            bankState = c->pluginState;
            bankCache = transistorBassBank (bankState);
        }
        return bankCache ? &*bankCache : nullptr;
    }
    std::vector<std::uint8_t> bankState;
    std::optional<TransistorBassBank> bankCache;

    static juce::Rectangle<float> transistorBassRowButton (juce::Rectangle<float> r, int i)
    {
        const auto w = r.getWidth() * 0.5f;
        return juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (1.5f, 0.0f);
    }

    void transistorBassRowClick (const juce::String& which, juce::Rectangle<float> r, const juce::MouseEvent& e)
    {
        const auto* c = channelNow();
        if (c == nullptr || ! transistorBassBank (c->pluginState))
            return;
        if (which == "tbrowreadwrite")
        {
            const auto read = transistorBassRowButton (r, 0).contains (e.position);
            auto next = c->pluginState;
            if (! (read ? transistorBassReadPatch (next.edit()) : transistorBassWritePatch (next.edit())) || next == c->pluginState)
                return;
            ref.edit (engine, [next = std::move (next)] (ChannelDef& d) { d.pluginState = next; });
            syncKnobs (true);
            repaint();
            return;
        }
        if (which != "tbrowseqname" && which != "tbrowpatchname")
            return;
        const auto patch = which == "tbrowpatchname";
        if (e.mods.isPopupMenu())
        {
            if (auto* k = knobFor (patch ? "Patch number" : "Sequence number"))
                showTransistorBassList (patch, *k);
            return;
        }
        renameTransistorBass (patch);
    }

    // FL's right-click list on the SEQUENCE / PATCH wheels: the 128 with their names, the shown one ticked
    void showTransistorBassList (bool patch, juce::Slider& knob)
    {
        const auto* c = channelNow();
        const auto bank = c != nullptr ? transistorBassBank (c->pluginState) : std::nullopt;
        if (! bank)
            return;
        juce::PopupMenu menu, more;
        const auto current = patch ? bank->patch : bank->sequence;
        for (int i = 0; i < 128; ++i)
        {
            const auto& name = patch ? bank->patches[(std::size_t) i] : bank->sequences[(std::size_t) i];
            const auto text = juce::String (i + 1) + "  " + (name.empty() ? tr ("(no name)") : lynx::utf8text::toJuce (name));
            auto& into = i < 64 ? menu : more;
            into.addItem (text, true, i == current, [safe = juce::Component::SafePointer<juce::Slider> (&knob), i] {
                if (safe != nullptr)
                    safe->setValue ((double) i, juce::sendNotificationSync);
            });
        }
        menu.addSeparator();
        menu.addSubMenu ("65 - 128", more);
        menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition()); // (the page draws the number; its slider is hidden)
    }

    void renameTransistorBass (bool patch)
    {
        const auto* c = channelNow();
        const auto bank = c != nullptr ? transistorBassBank (c->pluginState) : std::nullopt;
        if (! bank)
            return;
        const auto index = patch ? bank->patch : bank->sequence;
        const auto& old = patch ? bank->patches[(std::size_t) index] : bank->sequences[(std::size_t) index];
        auto* box = new juce::AlertWindow (patch ? tr ("Patch name") : tr ("Sequence name"), {}, juce::MessageBoxIconType::NoIcon, this);
        box->addTextEditor ("name", lynx::utf8text::toJuce (old));
        box->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        box->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        box->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<ModelPanel> (this), box, patch, index] (int result) {
            if (safe == nullptr || result != 1)
                return;
            const auto* ch = safe->channelNow();
            if (ch == nullptr)
                return;
            auto next = ch->pluginState;
            if (! transistorBassRename (next.edit(), patch, index, box->getTextEditorContents ("name").toStdString()) || next == ch->pluginState)
                return;
            safe->ref.edit (safe->engine, [next = std::move (next)] (ChannelDef& d) { d.pluginState = next; });
            safe->repaint();
        }), true);
    }

    // the step numbers under the sequence, lit up to its length (round 168q2)
    void paintTransistorBassSteps (juce::Graphics& g, juce::Rectangle<float> r, float f)
    {
        using namespace theme;
        const auto* c = channelNow();
        const auto prog = c != nullptr ? transistorBassProgram (c->pluginState) : std::nullopt;
        const auto length = prog ? juce::jlimit (1, 16, prog->length) : 16;
        const auto w = r.getWidth() / 16.0f;
        g.setFont (font (juce::jmax (8.0f, 10.0f * f), true));
        for (int i = 0; i < 16; ++i)
        {
            const auto cell = juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (2.0f * f, 4.0f * f);
            const auto in = i < length;
            g.setColour (in ? accent.withAlpha (theme::alpha::tint) : colour::bg3);
            g.fillRoundedRectangle (cell, radius::sm * f);
            g.setColour (in ? colour::textPrimary : colour::textDisabled);
            g.drawText (juce::String (i + 1), cell, juce::Justification::centred, false);
        }
    }

    static constexpr int transistorBassTools = 3;
    juce::Rectangle<float> transistorBassToolCell (juce::Rectangle<float> r, int i) const
    {
        const auto h = r.getHeight() / (float) transistorBassTools;
        return juce::Rectangle<float> (r.getX(), r.getY() + h * (float) i, r.getWidth(), h).reduced (2.0f * layoutFactor());
    }

    void paintTransistorBassTools (juce::Graphics& g, juce::Rectangle<float> r, float f)
    {
        using namespace theme;
        const juce::String caps[] = { tr ("Clear"), juce::String::fromUTF8 ("Oct +"), juce::String::fromUTF8 ("Oct \xe2\x88\x92") };
        for (int i = 0; i < transistorBassTools; ++i)
        {
            const auto cell = transistorBassToolCell (r, i);
            skin::button (g, cell, false, false, accent, radius::sm * f);
            g.setColour (colour::textPrimary);
            g.setFont (font (juce::jmax (8.0f, juce::jmin (10.0f * f, cell.getHeight() * 0.45f)), true));
            lynx::textcache::drawFittedText (g, caps[i], cell.toNearestInt(), juce::Justification::centred, 1, 1.0f);
        }
    }

    int transistorBassToolButton (const plugui::LayoutItem& item, juce::Point<float> p) const
    {
        for (int i = 0; i < transistorBassTools; ++i)
            if (transistorBassToolCell (layoutRect (item), i).contains (p))
                return i;
        return -1;
    }

    // Round 190nr (GitHub discussion #202, a LYNX extra: FL's Transistor Bass copies a sequence only to another
    // Transistor Bass): the shown program's sequence as notes (core: transistorBassSequenceNotes) for the Piano roll's
    // note clipboard and the MIDI clipboard, or a MIDI file
    void paintTransistorBassMidi (juce::Graphics& g, const juce::String& which, juce::Rectangle<float> r, float f)
    {
        using namespace theme;
        const auto cell = r.reduced (1.0f * f);
        skin::button (g, cell, false, false, accent, radius::sm * f);
        g.setColour (colour::textPrimary);
        g.setFont (font (juce::jmax (8.0f, juce::jmin (10.0f * f, cell.getHeight() * 0.5f)), true));
        lynx::textcache::drawFittedText (g, which == "tbseqmidicopy" ? tr ("Copy as MIDI") : tr ("Export MIDI..."), cell.toNearestInt(), juce::Justification::centred, 1, 1.0f);
    }

    std::vector<Note> transistorBassNotes() const
    {
        const auto* c = channelNow();
        return c != nullptr ? transistorBassSequenceNotes (c->pluginState, engine.getSong().bpm) : std::vector<Note> {};
    }

    void transistorBassCopyMidi()
    {
        auto notes = transistorBassNotes();
        if (notes.empty())
        {
            ui::postHint ({ tr ("The sequence has no notes: turn on the gate of a step first") }, 2500);
            return;
        }
        const auto* c = channelNow();
        midiclipboard::put (MidiFileIo::writeNotes (engine.getSong(), notes, c != nullptr ? c->name : std::string()));
        const auto count = (int) notes.size();
        PianoRollComponent::setNoteClipboard (std::move (notes));
        ui::postHint ({ trKeys ("Copied {0} notes of the sequence: {1} pastes them in the Piano roll", { juce::String (count), ui::keytext::action ("pianoRoll.paste") }) }, 2500);
    }

    void transistorBassExportMidi()
    {
        const auto notes = transistorBassNotes();
        if (notes.empty())
        {
            ui::postHint ({ tr ("The sequence has no notes: turn on the gate of a step first") }, 2500);
            return;
        }
        const auto* c = channelNow();
        const auto name = c != nullptr && ! c->name.empty() ? juce::File::createLegalFileName (lynx::utf8text::toJuce (c->name)) : juce::String ("Transistor Bass");
        auto smf = std::make_shared<juce::MemoryBlock> (MidiFileIo::writeNotes (engine.getSong(), notes, c != nullptr ? c->name : std::string()));
        chooser = lynx::ui::makeFileChooser (tr ("Export the sequence as a MIDI file"),
                                             juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (name + ".mid"), "*.mid");
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                                 [smf] (const juce::FileChooser& fc) {
                                     auto file = fc.getResult();
                                     if (file == juce::File())
                                         return;
                                     if (! file.hasFileExtension ("mid;midi"))
                                         file = file.withFileExtension ("mid");
                                     if (! safewrite::replaceWithData (file, smf->getData(), smf->getSize()))
                                         juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, juce::String ("MIDI"),
                                                                                 tr ("Could not write {0}", { file.getFullPathName() }));
                                 });
    }

    // FL's CLEAR (gates, slides and accents off, notes C5) and its octave up / down buttons on the whole sequence
    void transistorBassToolAction (int button)
    {
        const auto* c = channelNow();
        if (c == nullptr)
            return;
        auto next = c->pluginState;
        if (! (button == 0 ? transistorBassClearSequence (next.edit()) : transistorBassShiftSequence (next.edit(), button == 1 ? 1 : -1)))
            return;
        ref.edit (engine, [next = std::move (next)] (ChannelDef& d) { d.pluginState = next; });
        syncKnobs();
        repaint();
    }

    juce::Image beepMapCache;
    std::vector<std::uint8_t> beepMapCacheState;
    std::string granulizerPeaksPath;
    std::vector<float> granulizerPeaks;

    void loadGranulizerSample (const juce::File& file)
    {
        if (! takesSample() || ! file.existsAsFile())
            return;
        if (engine.getSampleLibrary().load (file.getFullPathName()) == nullptr)
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Sample"), tr ("Could not read {0}", { file.getFileName() }));
            return;
        }
        ref.edit (engine, [path = file.getFullPathName().toStdString()] (ChannelDef& d) { d.samplePath = path; });
        if (sampleButton.isVisible())
            ui::setHint (sampleButton, file.getFullPathName());
        repaint();
    }
    bool dropHighlight = false;

    // Fruity Granulizer: what the keys move (Key to), where the slices come from (Transients), tempo lock and the beat
    // count it uses (REA_rodada165g-flgran165)
    void setupGranulizerModes (const ChannelDef& def)
    {
        const auto keyMode = granulizerMode (def.pluginState, 1), sliceMode = granulizerMode (def.pluginState, 0),
                   sync = granulizerMode (def.pluginState, 2);
        if (! keyMode || ! sliceMode || ! sync)
            return;
        granulizerModes = true;
        auto label = [this] (juce::Label& l, const juce::String& text) {
            l.setText (text, juce::dontSendNotification);
            l.setFont (theme::font (theme::type::small));
            addAndMakeVisible (l);
        };
        label (granKeyToLabel, tr ("Key to"));
        granKeyTo.addItem (tr ("Pitch"), 1);
        granKeyTo.addItem (tr ("Percent"), 2);
        granKeyTo.addItem (tr ("Step"), 3);
        granKeyTo.addItem (tr ("Transient"), 4);
        granKeyTo.setSelectedId (std::clamp (*keyMode, 0, 3) + 1, juce::dontSendNotification);
        granKeyTo.setTooltip (tr ("What the keys do: Pitch = transpose; Percent = start point (sample time, C5 to C7); "
                                  "Step = start point in 16th notes (song time); Transient = start at the slice of the key"));
        granKeyTo.onChange = [this] {
            const auto v = granKeyTo.getSelectedId() - 1;
            ref.edit (engine, [v] (ChannelDef& d) { granulizerSetMode (d.pluginState.edit(), 1, v); });
            if (v == 3 && granTransients.getSelectedId() == 1) // as FL: transient keys switch slice detection on
                granTransients.setSelectedId (3, juce::dontSendNotification);
        };
        addAndMakeVisible (granKeyTo);
        label (granTransientsLabel, tr ("Transients"));
        granTransients.addItem (tr ("Off"), 1);
        granTransients.addItem (tr ("Use regions"), 2);
        granTransients.addItem (tr ("Detect"), 3);
        granTransients.setSelectedId (std::clamp (*sliceMode, 0, 2) + 1, juce::dontSendNotification);
        granTransients.setTooltip (tr ("Transients source: the sample's cue points / regions, or FL's automatic slicing. "
                                       "Grains then line up with the slices and the Transient hold knob sets how long each "
                                       "slice's first grain holds"));
        granTransients.onChange = [this] {
            const auto v = granTransients.getSelectedId() - 1;
            ref.edit (engine, [v] (ChannelDef& d) { granulizerSetMode (d.pluginState.edit(), 0, v); });
        };
        addAndMakeVisible (granTransients);
        granTempoLocked.setButtonText (tr ("Tempo locked"));
        granTempoLocked.setToggleState (*sync != 0, juce::dontSendNotification);
        granTempoLocked.setTooltip (tr ("Match song tempo: the sample plays once per its length in beats (the WAV's ACID "
                                        "beats, else Beats below). Loop is always on and Wave spacing has no effect while "
                                        "locked"));
        granTempoLocked.onClick = [this] {
            const auto on = granTempoLocked.getToggleState();
            ref.edit (engine, [on] (ChannelDef& d) { granulizerSetMode (d.pluginState.edit(), 2, on ? 1 : 0); });
        };
        addAndMakeVisible (granTempoLocked);
        label (granBeatsLabel, tr ("Beats (0 = the sample's own)"));
        granBeats.setSliderStyle (juce::Slider::LinearHorizontal);
        granBeats.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 20);
        granBeats.setRange (0.0, 1024.0, 0.01);
        granBeats.setValue (def.sampler.stretchBeats, juce::dontSendNotification);
        granBeats.setTooltip (tr ("The sample's length in beats for Tempo locked and the Step keys, as FL's time-stretch "
                                  "TIME; a WAV with ACID beats uses its own"));
        granBeats.onValueChange = [this] {
            const auto v = (float) granBeats.getValue();
            ref.edit (engine, [v] (ChannelDef& d) { d.sampler.stretchBeats = v; });
        };
        addAndMakeVisible (granBeats);
    }

    bool granulizerModes = false;
    juce::ComboBox granKeyTo, granTransients;
    juce::ToggleButton granTempoLocked;
    juce::Slider granBeats;
    juce::Label granKeyToLabel, granTransientsLabel, granBeatsLabel;

    AudioEngine& engine;
    ChannelRef ref;
    theme::LiveColour accent { skin::colour::crimson }; // the plugin page's accent (ui/PluginSkin.h; issue #454: follows a live accent)
    skin::Style pageStyle = skin::Style::glow;     // the plugin page's automatic style (round 126)
    skin::Art pageArt = skin::Art::none;           // its own art (round 170j: Themed)
    std::unique_ptr<skin::ArtLayer> artLayer;      // the art's moving part (petals, a glowing trefoil...)
    bool sakura = true, boobass = false, drumsynth = false, harmless = false, harmor = false, gms = false, morphine = false, ogun = false, autogun = false, transistorBass = false, transistorBassMobile = false, miniSynth = false, dx10 = false, kepler = false, keplerExo = false, poizone = false,
         fruitkick = false, bassdrum = false, toxic = false, threeOsc = false, simSynth = false, wasp = false, plucked = false, beepMap = false,
         sawer = false, flKeys = false, granulizer = false, drumaxx = false, slayer = false, fruityDance = false, pocketSuperSaw = false, braid = false, lynxDrum = false, sytrus = false, wavesFound = false,
         engineFilesMissing = false;
    natives::DataSource dataSource = natives::DataSource::notNeeded;
    int editorKey = 60;
    int drumPart = 0; // round 168p: the Drumaxx pad / DrumSynth Live key the per-part knobs edit
    std::vector<std::pair<juce::Slider*, const drumcontrols::Control*>> partKnobs;
    std::vector<std::pair<juce::Slider*, int>> modelKnobs; // a listed parameter's knob -> its index (issue #152)
    std::vector<std::pair<juce::Slider*, int>> stateKnobs; // round 192c: a knob of a page without a table -> its number in stateValues
    std::unique_ptr<sawpage::Page> sawPage;                 // round 190zv-C1: Pocket SuperSaw's FLM page
    std::vector<const juce::Slider*> automatedShown;      // the knobs showing their automation now
    std::uint32_t shownGeneration = 0;
    decltype (ChannelDef::pluginState) ownState;           // (round 192c: after this page's own knob)
    std::vector<float> ownParams;
    decltype (ChannelDef::pluginState) seenState;                  // the channel's state the knobs show (issue #152)
    std::vector<float> seenParams;
    int programTicks = 0;
    std::vector<std::unique_ptr<juce::Slider>> knobs;
    struct NameHash // (round 192c: a name looked up without a copy of it)
    {
        using is_transparent = void;
        std::size_t operator() (std::string_view s) const noexcept { return std::hash<std::string_view> {} (s); }
    };
    mutable std::unordered_map<std::string, std::size_t, NameHash, std::equal_to<>> knobPlaces; // knobFor's: a name's place in knobs
    const plugui::Layout* layout = nullptr;
    plugui::Layout hostedLayout;
    std::string hostedName;
    const modelparams::Table* modelTable = nullptr; // the engine's listed parameters (round 168n)
    activity::Light hitLight; // round 190sy: the drum's hit pad (its light) and a click's held note
    bool hitHeld = false;
    InstrumentKind instrumentKind = InstrumentKind::synth;
    const plugui::LayoutItem* stepperDrag = nullptr; // (round 169h)
    float stepperDragY = 0.0f;
    int stepperDragged = 0;
    int page = 0; // the layout's page shown (pageTabs items switch it; round 168n)
    const plugui::LayoutItem* xyItem = nullptr; // the pad being dragged
    juce::TextButton sampleButton; // (a Granulizer node: round 165c)
    std::unique_ptr<juce::FileChooser> chooser;
};

// FL's Sampler › "Precomputed effects", the loop flags and the declicking mode (REA_rodada167h §1–§3): computed once on
// the sample when the channel changes (core/SamplePrecompute.h). Opened from the Sampler settings.
class PrecomputePanel final : public juce::Component
{
public:
    PrecomputePanel (AudioEngine& e, ChannelRef c) : engine (e), ref (std::move (c))
    {
        const std::pair<juce::ToggleButton*, const char*> toggles[] = {
            { &removeDc, TR_NOOP ("Remove DC offset") }, { &normalize, TR_NOOP ("Normalize") }, { &polarity, TR_NOOP ("Reverse polarity") },
            { &fadeStereo, TR_NOOP ("Fade stereo") }, { &swapStereo, TR_NOOP ("Swap stereo") },
            { &useLoops, TR_NOOP ("Use loop points") }, { &pingPong, TR_NOOP ("Ping pong loop") } };
        for (auto [b, text] : toggles)
        {
            b->setButtonText (tr (text));
            b->onClick = [this] { apply(); };
            addAndMakeVisible (b);
        }
        normalize.setTooltip (tr ("Raises the sample so its loudest point reaches 0 dB"));
        fadeStereo.setTooltip (tr ("The left channel fades out over the sample while the right one fades in"));
        useLoops.setTooltip (tr ("Plays the loop stored in the sample file (WAV loop points)"));
        pingPong.setTooltip (tr ("The loop plays forward, then backward"));
        const std::tuple<juce::Slider*, juce::Label*, const char*, double> knobs[] = {
            { &fadeIn, &fadeInLabel, TR_NOOP ("Fade in"), 1024.0 }, { &fadeOut, &fadeOutLabel, TR_NOOP ("Fade out"), 1024.0 },
            { &crossfade, &crossfadeLabel, TR_NOOP ("Crossfade"), 2048.0 }, { &trim, &trimLabel, TR_NOOP ("Trim"), 32768.0 } };
        for (auto [k, label, text, hi] : knobs)
        {
            k->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
            k->setRange (0.0, hi, 1.0);
            k->setDoubleClickReturnValue (true, 0.0);
            k->onValueChange = [this] { apply(); };
            addAndMakeVisible (k);
            label->setText (tr (text), juce::dontSendNotification);
            label->setJustificationType (juce::Justification::centred);
            addAndMakeVisible (label);
        }
        auto percent = [] (double hi) { return [hi] (double v) { return juce::String (v / hi * 100.0, 1) + "%"; }; };
        fadeIn.textFromValueFunction = percent (1024.0);
        fadeOut.textFromValueFunction = percent (1024.0);
        crossfade.textFromValueFunction = percent (2048.0);
        trim.textFromValueFunction = [] (double v) {
            return v <= 0.0 ? tr ("Off") : juce::String (20.0 * std::log10 (v / 32768.0), 1) + " dB";
        };
        fadeIn.setTooltip (tr ("Fades the sample in: 25% ramps over the whole sample, 100% over its last quarter"));
        fadeOut.setTooltip (tr ("Fades the sample out: 25% over the whole sample, 100% within its first quarter"));
        crossfade.setTooltip (tr ("Crossfades the loop's end into its start (a share of the loop), for a smooth loop"));
        trim.setTooltip (tr ("Cuts the silence below this level at the sample's start and end"));
        declickLabel.setText (tr ("Declicking mode"), juce::dontSendNotification);
        addAndMakeVisible (declickLabel);
        for (const auto* name : samplerpage::declickModeNames) // (FL's items, round 190dh)
            declick.addItem (tr (name), declick.getNumItems() + 1);
        declick.setTooltip (tr ("How fast a cut note fades out: 10 ms (out only, transient no bleeding), 20 ms (transient, generic), 100 ms (smooth), 200 ms (crossfade)"));
        declick.onChange = [this] { apply(); };
        addAndMakeVisible (declick);

        // FL's legacy effects page (REA_rodada167l §1): FL's knob ranges, defaults and hints
        legacyHeader.setText (tr ("Legacy effects"), juce::dontSendNotification);
        legacyHeader.setFont (theme::font (theme::px (13.0f), true));
        addAndMakeVisible (legacyHeader);
        const std::tuple<juce::Slider*, juce::Label*, const char*, const char*, double, double, double> legacy[] = {
            { &boost, &boostLabel, TR_NOOP ("Boost"), TR_NOOP ("Boosts the gain"), 0.0, 256.0, 0.0 },
            { &eq, &eqLabel, TR_NOOP ("EQ"), TR_NOOP ("Shifts the frequency balance"), 0.0, 256.0, 128.0 },
            { &ringMix, &ringMixLabel, TR_NOOP ("RM mix"), TR_NOOP ("Ring modulation mix"), 0.0, 256.0, 0.0 },
            { &ringFreq, &ringFreqLabel, TR_NOOP ("RM freq"), TR_NOOP ("Ring modulation frequency"), 0.0, 256.0, 128.0 },
            { &pogo, &pogoLabel, TR_NOOP ("Pogo"), TR_NOOP ("Pogo effect"), 0.0, 512.0, 256.0 },
            { &cutoff, &cutoffLabel, TR_NOOP ("Cut"), TR_NOOP ("Filter cutoff"), 16.0, 1024.0, 1024.0 },
            { &resonance, &resonanceLabel, TR_NOOP ("Res"), TR_NOOP ("Filter resonance"), 0.0, 640.0, 0.0 },
            { &stereoDelay, &stereoDelayLabel, TR_NOOP ("Stereo delay"), TR_NOOP ("Stereo delay"), 0.0, 4096.0, 2048.0 },
            { &reverbAmount, &reverbLabel, TR_NOOP ("Reverb"), TR_NOOP ("Reverb amount"), 0.0, 256.0, 0.0 } };
        for (auto [k, label, text, hint, lo, hi, def] : legacy)
        {
            k->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 18);
            k->setRange (lo, hi, 1.0);
            k->setValue (def, juce::dontSendNotification);
            k->setDoubleClickReturnValue (true, def);
            k->setTooltip (tr (hint));
            k->onValueChange = [this] { apply(); };
            addAndMakeVisible (k);
            label->setText (tr (text), juce::dontSendNotification);
            label->setJustificationType (juce::Justification::centred);
            addAndMakeVisible (label);
        }
        reverbType.addItemList ({ tr ("Type 1"), tr ("Type 2") }, 1);
        reverbType.setTooltip (tr ("Reverb type"));
        reverbType.onChange = [this] { apply(); };
        addAndMakeVisible (reverbType);
        clip.setButtonText (tr ("Clip"));
        clip.setTooltip (tr ("Add clipping at 0dB"));
        clip.onClick = [this] { apply(); };
        addAndMakeVisible (clip);
        load();
        setSize (500, 560);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (12);
        auto rows = area.removeFromTop (4 * 26);
        auto left = rows.removeFromLeft (rows.getWidth() / 2);
        for (auto* b : { &removeDc, &normalize, &polarity, &fadeStereo })
            b->setBounds (left.removeFromTop (26));
        for (auto* b : { &swapStereo, &useLoops, &pingPong })
            b->setBounds (rows.removeFromTop (26));
        area.removeFromTop (10);
        auto knobRow = area.removeFromTop (110);
        const auto w = knobRow.getWidth() / 4;
        for (auto [k, label] : { std::pair { &fadeIn, &fadeInLabel }, { &fadeOut, &fadeOutLabel }, { &crossfade, &crossfadeLabel }, { &trim, &trimLabel } })
        {
            auto column = knobRow.removeFromLeft (w);
            label->setBounds (column.removeFromTop (18));
            k->setBounds (column);
        }
        area.removeFromTop (12);
        auto row = area.removeFromTop (26);
        declickLabel.setBounds (row.removeFromLeft (140));
        declick.setBounds (row.removeFromLeft (220));

        area.removeFromTop (14);
        legacyHeader.setBounds (area.removeFromTop (20));
        auto layoutRow = [] (juce::Rectangle<int> r, std::initializer_list<std::pair<juce::Slider*, juce::Label*>> knobs) {
            const auto w = r.getWidth() / 5;
            for (auto [k, label] : knobs)
            {
                auto column = r.removeFromLeft (w);
                label->setBounds (column.removeFromTop (18));
                k->setBounds (column);
            }
            return r;
        };
        layoutRow (area.removeFromTop (96), { { &boost, &boostLabel }, { &eq, &eqLabel }, { &ringMix, &ringMixLabel }, { &ringFreq, &ringFreqLabel }, { &pogo, &pogoLabel } });
        area.removeFromTop (6);
        auto last = layoutRow (area.removeFromTop (96), { { &cutoff, &cutoffLabel }, { &resonance, &resonanceLabel }, { &stereoDelay, &stereoDelayLabel }, { &reverbAmount, &reverbLabel } });
        last.removeFromTop (22);
        reverbType.setBounds (last.removeFromTop (24).reduced (4, 0));
        last.removeFromTop (8);
        clip.setBounds (last.removeFromTop (24).reduced (4, 0));
    }

private:
    void load()
    {
        const auto* c = ref.get (engine);
        if (c == nullptr)
            return;
        const juce::ScopedValueSetter<bool> guard (loading, true);
        const auto& p = c->sampler.precompute;
        removeDc.setToggleState (p.removeDc, juce::dontSendNotification);
        normalize.setToggleState (p.normalize, juce::dontSendNotification);
        polarity.setToggleState (p.reversePolarity, juce::dontSendNotification);
        fadeStereo.setToggleState (p.fadeStereo, juce::dontSendNotification);
        swapStereo.setToggleState (p.swapStereo, juce::dontSendNotification);
        useLoops.setToggleState (c->sampler.useLoopPoints, juce::dontSendNotification);
        pingPong.setToggleState (p.pingPong, juce::dontSendNotification);
        fadeIn.setValue (p.fadeIn, juce::dontSendNotification);
        fadeOut.setValue (p.fadeOut, juce::dontSendNotification);
        crossfade.setValue (p.crossfade, juce::dontSendNotification);
        trim.setValue (p.trim, juce::dontSendNotification);
        boost.setValue (p.boost, juce::dontSendNotification);
        eq.setValue (p.eq, juce::dontSendNotification);
        ringMix.setValue (p.ringMix, juce::dontSendNotification);
        ringFreq.setValue (p.ringFreq, juce::dontSendNotification);
        pogo.setValue (p.pogo, juce::dontSendNotification);
        cutoff.setValue (p.cutoff, juce::dontSendNotification);
        resonance.setValue (p.resonance, juce::dontSendNotification);
        stereoDelay.setValue (p.stereoDelay, juce::dontSendNotification);
        reverbAmount.setValue (p.reverb, juce::dontSendNotification);
        reverbType.setSelectedId (p.reverbType == 0 ? 1 : 2, juce::dontSendNotification);
        clip.setToggleState (p.clip, juce::dontSendNotification);
        declick.setSelectedId (juce::jlimit (0, 5, c->sampler.declickMode) + 1, juce::dontSendNotification);
    }

    void apply()
    {
        if (loading)
            return;
        SamplePrecompute p;
        p.removeDc = removeDc.getToggleState();
        p.normalize = normalize.getToggleState();
        p.reversePolarity = polarity.getToggleState();
        p.fadeStereo = fadeStereo.getToggleState();
        p.swapStereo = swapStereo.getToggleState();
        p.pingPong = pingPong.getToggleState();
        p.fadeIn = (int) fadeIn.getValue();
        p.fadeOut = (int) fadeOut.getValue();
        p.crossfade = (int) crossfade.getValue();
        p.trim = (int) trim.getValue();
        p.boost = (int) boost.getValue();
        p.eq = (int) eq.getValue();
        p.ringMix = (int) ringMix.getValue();
        p.ringFreq = (int) ringFreq.getValue();
        p.pogo = (int) pogo.getValue();
        p.cutoff = (int) cutoff.getValue();
        p.resonance = (int) resonance.getValue();
        p.stereoDelay = (int) stereoDelay.getValue();
        p.reverb = (int) reverbAmount.getValue();
        p.reverbType = reverbType.getSelectedId() == 1 ? 0 : 1;
        p.clip = clip.getToggleState();
        const auto loops = useLoops.getToggleState();
        const auto mode = juce::jlimit (0, 5, declick.getSelectedId() - 1);
        const auto* c = ref.get (engine);
        if (c == nullptr || (c->sampler.precompute == p && c->sampler.useLoopPoints == loops && c->sampler.declickMode == mode))
            return;
        ref.edit (engine, [p, loops, mode] (ChannelDef& d) {
            d.sampler.precompute = p;
            d.sampler.useLoopPoints = loops;
            d.sampler.declickMode = mode;
        });
    }

    AudioEngine& engine;
    ChannelRef ref;
    bool loading = false;
    juce::ToggleButton removeDc, normalize, polarity, fadeStereo, swapStereo, useLoops, pingPong;
    juce::Slider fadeIn, fadeOut, crossfade, trim;
    juce::Label fadeInLabel, fadeOutLabel, crossfadeLabel, trimLabel, declickLabel;
    juce::ComboBox declick;
    juce::Label legacyHeader;
    juce::Slider boost, eq, ringMix, ringFreq, pogo, cutoff, resonance, stereoDelay, reverbAmount;
    juce::Label boostLabel, eqLabel, ringMixLabel, ringFreqLabel, pogoLabel, cutoffLabel, resonanceLabel, stereoDelayLabel, reverbLabel;
    juce::ComboBox reverbType;
    juce::ToggleButton clip;
};

// FL's Load button of the sampler's File row (round 190df): an icon button that also takes the mouse wheel (FL steps
// through the sample history with it [OpenBtnMouseWheel 0xf68f50])
class WheelIconButton final : public IconButton
{
public:
    using IconButton::IconButton;
    std::function<void (int)> onWheel; // +1 up, -1 down
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (onWheel != nullptr && w.deltaY != 0.0f)
            onWheel (w.deltaY > 0.0f ? 1 : -1);
        else
            IconButton::mouseWheelMove (e, w);
    }
};

// FL's "effects target" selector at the head of the Precomputed effects box (round 190dh; form TPluginForm
// FXPanel.EffectsTargetSelect, 46 x 19, two cells; EffectsTargetSelectChange 0xf616d0 shows FXLegacyPanel for cell 1):
// a wrench (the effects) and the legacy effects
class EffectsTargetSelect final : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void (int)> onChange;
    int getIndex() const noexcept { return index; }
    void setIndex (int i)
    {
        if (i != index)
        {
            index = i;
            repaint();
        }
    }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        for (int i = 0; i < 2; ++i)
        {
            auto cell = b.withWidth (b.getWidth() / 2.0f).translated ((float) i * b.getWidth() / 2.0f, 0.0f).reduced (1.0f);
            g.setColour (i == index ? theme::colour::bg6 : theme::colour::bg3);
            g.fillRoundedRectangle (cell, 2.0f);
            const auto colour = i == index ? theme::colour::warning : theme::colour::textSecondary;
            const auto icon = cell.withSizeKeepingCentre (cell.getHeight() - 3.0f, cell.getHeight() - 3.0f);
            if (i == 1)
                icons::draw (g, Icon::mic, icon, colour);
            else
            {
                // a wrench: a handle and an open jaw
                const auto u = icon.getWidth() / 24.0f;
                juce::Path p;
                p.startNewSubPath (icon.getX() + 5.0f * u, icon.getBottom() - 5.0f * u);
                p.lineTo (icon.getX() + 14.0f * u, icon.getY() + 10.0f * u);
                g.setColour (colour);
                g.strokePath (p, juce::PathStrokeType (3.2f * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                juce::Path jaw;
                jaw.addCentredArc (icon.getX() + 16.5f * u, icon.getY() + 7.5f * u, 5.0f * u, 5.0f * u, 0.0f, 0.9f, 5.4f, true);
                g.strokePath (jaw, juce::PathStrokeType (2.6f * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto i = e.x < getWidth() / 2 ? 0 : 1;
        if (i != index)
        {
            index = i;
            repaint();
            if (onChange != nullptr)
                onChange (index);
        }
    }

private:
    int index = 0;
};

// The Sampler page (round 190dh: FL's Sampler page, form TPluginForm.SmpSheet, 561 x 399, and the FL 2026 shot
// dock188a): File row, Content, Playback | Time stretching, Precomputed effects; the waveform; then "LYNX extras", the
// sampler controls FL's page has no place for (Gain, the envelope, the filter, Cut itself, Porta, Modulation).
class SettingsPanel final : public juce::Component,
                            public juce::DragAndDropTarget,
                            public juce::FileDragAndDropTarget,
                            private juce::ChangeListener,
                            private juce::ScrollBar::Listener,
                            private juce::Timer
{
public:
    // the page in FL's form units (FL's 561 x 399 sheet, then LYNX's extras below it)
    static constexpr int designWidth = 558, designHeight = 524;
    static constexpr int clipDesignHeight = 390; // an audio clip's page: FL's sheet without LYNX's extras under it
    static constexpr float defaultScale = 1.25f;

    SettingsPanel (AudioEngine& e, ChannelRef c)
        : engine (e),
          ref (std::move (c))
    {
        if (const auto* def = ref.get (engine))
            clipChannel = def->instrument == InstrumentKind::audioClip;
        // ---- File row (round 190df; form GrooveBox, shot dock188a fl-05) ----
        fileLabel.setText (tr ("File"), juce::dontSendNotification);
        fileLabel.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (fileLabel);
        fileName.setMinimumHorizontalScale (1.0f);
        addAndMakeVisible (fileName);
        loadButton.setTooltip (tr ("Load sample file... / Sample history"));
        loadButton.onClick = [this] { chooseSample(); };
        loadButton.onRightClick = [this] { showSampleHistory(); };
        loadButton.onWheel = [this] (int delta) {
            if (const auto* c = current())
                if (const auto next = samplehistory::step (c->samplePath, delta))
                    replaceSample (juce::File (lynx::utf8text::toJuce (next->c_str())));
        };
        locateButton.setTooltip (tr ("Locate sample in browser"));
        locateButton.onClick = [this] {
            if (const auto* c = current(); c != nullptr && ! c->samplePath.empty() && locateInBrowserHandler())
                locateInBrowserHandler() (juce::File (lynx::utf8text::toJuce (c->samplePath)));
        };
        removeButton.setTooltip (tr ("Remove sample"));
        removeButton.onClick = [this] { removeSample(); };
        for (auto* b : { &loadButton, &locateButton, &removeButton })
        {
            b->setFlat (false);
            addAndMakeVisible (b);
        }

        // ---- Content (form WavePanel) ----
        toggle (keepOnDisk, TR_NOOP ("Keep on disk"), TR_NOOP ("Stream sample from hard disk when possible"));
        keepOnDisk.setTooltip (tr ("Stream sample from hard disk when possible") + " - "
                               + tr ("FL's option, kept for FL projects: LYNX streams samples longer than 30 s from its disk cache by itself"));
        toggle (resampleBox, TR_NOOP ("Resample"), TR_NOOP ("Upsample to mixing frequency"));
        resampleBox.setTooltip (tr ("Upsample to mixing frequency") + " - " + tr ("FL's option, kept for FL projects: LYNX resamples in real time"));
        toggle (loadRegionsBox, TR_NOOP ("Load regions"), nullptr);
        loadRegionsBox.setTooltip (tr ("Load sample regions and REX / ZGR beat markers") + " - " + tr ("FL's option, kept for FL projects"));
        toggle (loadMarkersBox, TR_NOOP ("Load slice markers"), nullptr);
        loadMarkersBox.setTooltip (tr ("Load ACID and Apple Loops beat markers") + " - " + tr ("FL's option, kept for FL projects"));
        declickLabel.setText (tr ("Declicking mode"), juce::dontSendNotification);
        addAndMakeVisible (declickLabel);
        for (const auto* name : samplerpage::declickModeNames)
            declick.addItem (tr (name), declick.getNumItems() + 1);
        declick.setTooltip (tr ("Declicking method") + " - "
                            + tr ("How fast a cut note fades out: 10 ms (out only, transient no bleeding), 20 ms (transient, generic), 100 ms (smooth), 200 ms (crossfade)"));
        declick.onChange = [this] { apply (&declick); };
        addAndMakeVisible (declick);
        declick.getProperties().set ("lynxFlCombo", true); // FL's small "▸", the text takes the box (round 190zg)

        // ---- Playback (form LoopPanel) ----
        knob (startOffsetKnob, startOffsetLabel, TR_NOOP ("Start offset"), TR_NOOP ("Sample start offset"), 0.0, 1.0, 1.0 / 16384.0, 0.0);
        startOffsetKnob.textFromValueFunction = [] (double v) { return juce::String (v * 100.0, 1) + " %"; };
        knob (loopStartKnob, loopStartLabel, TR_NOOP ("Start"), TR_NOOP ("Loop start position"), 0.0, 1.0, 1.0, 0.0);
        knob (loopEndKnob, loopEndLabel, TR_NOOP ("End"), TR_NOOP ("Loop end position"), 0.0, 1.0, 1.0, 0.0);
        for (auto* k : { &loopStartKnob, &loopEndKnob })
            k->textFromValueFunction = [] (double v) { return juce::String ((juce::int64) std::llround (v)); }; // (frames)
        toggle (useLoops, TR_NOOP ("Use loop points"), TR_NOOP ("Use sample loop points"));
        toggle (pingPong, TR_NOOP ("Ping pong loop"), TR_NOOP ("Loop forward / backward"));

        // ---- Time stretching (form StretchPanel) ----
        knob (stretchPitchKnob, stretchPitchLabel, TR_NOOP ("Pitch"), TR_NOOP ("Pitch shift"), -1200.0, 1200.0, 1.0, 0.0);
        stretchPitchKnob.textFromValueFunction = [] (double v) { return tr ("{0} cents", { (v > 0.5 ? "+" : "") + juce::String (juce::roundToInt (v)) }); };
        stretchPitchKnob.onDragEnd = [this] { apply (&stretchPitchRelease); }; // (round 190ud: FL's StretchTimeWheelRelease)
        knob (mulKnob, mulLabel, TR_NOOP ("Mul"), TR_NOOP ("Time stretch (multiplicator)"), -20000.0, 20000.0, 1.0, 0.0);
        // (live check 190ew SMP-5: FL's hint reads "105.70%")
        mulKnob.textFromValueFunction = [] (double v) { return juce::String (samplerpage::mulText ((int) v)); };
        knob (stretch, stretchLabel, TR_NOOP ("Time"), TR_NOOP ("Time stretch (time)"), 0.0, 1024.0, 0.01, 0.0);
        stretch.textFromValueFunction = [] (double v) { return v <= 0.0 ? tr ("(none)") : tr ("{0} beats", { juce::String (v, 2) }); };
        // issue #32 #7: "Fit to tempo" sets exact lengths (16.45 beats for a loop with a tail, 128 for 32 bars)
        stretch.setSkewFactorFromMidPoint (16.0);
        stretch.addMouseListener (&stretchMenu, false);
        modeLabel.setText (trc ("@time stretching: Mode"), juce::dontSendNotification); // (round 190zg: it "Modo")
        addAndMakeVisible (modeLabel);
        for (int i = 0; i < samplerpage::modeItemCount; ++i)
        {
            if (samplerpage::modeItems[i].header)
                stretchMethod.addSectionHeading (tr (samplerpage::modeItems[i].name));
            else
                stretchMethod.addItem (tr (samplerpage::modeItems[i].name), i + 1);
        }
        stretchMethod.setTooltip (tr ("Stretching method") + " - " + tr ("Resample") + " / "
                                  + tr ("How the stretch keeping pitch is computed: General for full mixes and chords, Drums for loops and percussive sounds (attacks kept sharp), Vocal for a single voice or instrument"));
        stretchMethod.onChange = [this] { apply (&stretchMethod); };
        addAndMakeVisible (stretchMethod);
        stretchMethod.getProperties().set ("lynxFlCombo", true); // FL's small "▸", the text takes the box (round 190zg)

        // ---- Precomputed effects (form FXPanel) ----
        toggle (removeDc, TR_NOOP ("Remove DC offset"), TR_NOOP ("Center vertically"));
        toggle (normalize, TR_NOOP ("Normalize"), TR_NOOP ("Normalize to 0dB"));
        toggle (reverse, TR_NOOP ("Reverse"), TR_NOOP ("Flip horizontally"));
        toggle (polarity, TR_NOOP ("Reverse polarity"), TR_NOOP ("Flip vertically"));
        toggle (fadeStereo, TR_NOOP ("Fade stereo"), TR_NOOP ("Fade from left channel to right channel"));
        toggle (swapStereo, TR_NOOP ("Swap stereo"), TR_NOOP ("Swap left & right channels"));
        knob (regionStart, regionStartLabel, TR_NOOP ("Smp start"), TR_NOOP ("Sample start offset"), 0.0, 1.0, 1.0 / 16384.0, 0.0);
        knob (lengthKnob, lengthLabel, TR_NOOP ("Length"), TR_NOOP ("Sample end offset"), 0.0, 1.0, 1.0 / 16384.0, 1.0);
        for (auto* k : { &regionStart, &lengthKnob })
            k->textFromValueFunction = [] (double v) { return juce::String (v * 100.0, 1) + " %"; };
        knob (fadeIn, fadeInLabel, TR_NOOP ("In"), TR_NOOP ("Quick fade in"), 0.0, 1024.0, 1.0, 0.0);
        knob (fadeOut, fadeOutLabel, TR_NOOP ("Out"), TR_NOOP ("Quick fade out"), 0.0, 1024.0, 1.0, 0.0);
        knob (crossfade, crossfadeLabel, TR_NOOP ("Crossfade"), TR_NOOP ("Crossfade loop"), 0.0, 1024.0, 1.0, 0.0);
        knob (trim, trimLabel, TR_NOOP ("Trim"), TR_NOOP ("Silence trimming threshold"), 0.0, 256.0, 1.0, 0.0);
        auto percent = [] (double hi) { return [hi] (double v) { return juce::String (v / hi * 100.0, 1) + " %"; }; };
        fadeIn.textFromValueFunction = percent (1024.0);
        fadeOut.textFromValueFunction = percent (1024.0);
        crossfade.textFromValueFunction = percent (2048.0); // (of the loop: FL's knob reaches half of it)
        trim.textFromValueFunction = [] (double v) { return v <= 0.0 ? tr ("Off") : juce::String (20.0 * std::log10 (v / 32768.0), 1) + " dB"; };
        effectsTarget.setTooltip (tr ("effects target"));
        effectsTarget.onChange = [this] (int) { showLegacy(); };
        addAndMakeVisible (effectsTarget);
        // the legacy effects (form FXLegacyPanel; REA round 167l §1: FL's ranges and defaults)
        const std::tuple<MenuSlider*, juce::Label*, const char*, const char*, double, double, double> legacy[] = {
            { &boost, &boostLabel, TR_NOOP ("Boost"), TR_NOOP ("Boosts the gain"), 0.0, 256.0, 0.0 },
            { &eq, &eqLabel, TR_NOOP ("EQ"), TR_NOOP ("Shifts the frequency balance"), 0.0, 256.0, 128.0 },
            { &ringMix, &ringMixLabel, TR_NOOP ("RM mix"), TR_NOOP ("Ring modulation mix"), 0.0, 256.0, 0.0 },
            { &ringFreq, &ringFreqLabel, TR_NOOP ("RM freq"), TR_NOOP ("Ring modulation frequency"), 0.0, 256.0, 128.0 },
            { &legacyCut, &legacyCutLabel, TR_NOOP ("Cut"), TR_NOOP ("Filter cutoff"), 16.0, 1024.0, 1024.0 },
            { &legacyRes, &legacyResLabel, TR_NOOP ("Res"), TR_NOOP ("Filter resonance"), 0.0, 640.0, 0.0 },
            { &reverbAmount, &reverbLabel, TR_NOOP ("Reverb"), TR_NOOP ("Reverb amount"), 0.0, 256.0, 0.0 },
            { &stereoDelay, &stereoDelayLabel, TR_NOOP ("Stereo delay"), TR_NOOP ("Stereo delay"), 0.0, 4096.0, 2048.0 },
            { &pogo, &pogoLabel, TR_NOOP ("Pogo"), TR_NOOP ("Pogo effect"), 0.0, 512.0, 256.0 } };
        for (auto [k, label, text, hint, lo, hi, def] : legacy)
            knob (*k, *label, text, hint, lo, hi, 1.0, def);
        reverbType.addItemList ({ "A", "B" }, 1);
        reverbType.setTooltip (tr ("Reverb type"));
        reverbType.onChange = [this] { apply (&reverbType); };
        addChildComponent (reverbType);
        toggle (clip, TR_NOOP ("Clip"), TR_NOOP ("Add clipping at 0dB"));

        // ---- the waveform ----
        wave.setEmptyText (tr ("No sample loaded"));
        wave.setTooltip (tr ("Waveform") + " - " + tr ("click: preview the sample; mouse wheel: zoom"));
        wave.setWatermark (clipChannel ? tr ("Audio clip") : tr ("Sampler")); // (FL's audio clip page: "Audio Clip")
        wave.setCaptionVisible (false);
        wave.setZoomable (true);
        wave.setFollowsSamplerViews (true); // (round 190gw: the waveform menu's Spectrum / Multichannel views)
        wave.onViewChanged = [this] { waveScroll.setCurrentRange (wave.getViewStart(), wave.getViewEnd() - wave.getViewStart(), juce::dontSendNotification); };
        // round 190w: FL 2026 previews the sample when its display is clicked (from the start offset, to its end) and shows
        // the playback locator over it (What's New 21138; [SHOT] flgap190w burst n2 / o3)
        wave.onClick = [this] { previewFromDisplay(); };
        // round 190ey (live check 190ew SMP-7): FL's waveform menu on a right-click
        wave.onRightClick = [this] {
            auto menu = waveMenu();
            if (menu.getNumItems() > 0)
                menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&wave).withMousePosition());
        };
        // round 190im (R11, DF-113): FL's handles dragged on the waveform — the "Start" marker turns the Start offset knob,
        // the loop lines the loop Start / End knobs (Shift: the whole loop moves, as Shift on the knobs; FL)
        wave.setHandlesEditable (true);
        wave.onHandleDrag = [this] (ui::WaveformDisplay::Handle h, double v, bool shift) {
            using H = ui::WaveformDisplay::Handle;
            if (h == H::start)
            {
                startOffsetKnob.setValue (v, juce::sendNotificationSync);
                return;
            }
            if (shownFrames <= 1 || ! loopStartKnob.isEnabled())
                return;
            const juce::ScopedValueSetter<bool> shiftNow (shiftHeld, shift);
            auto& knob = h == H::loopStart ? loopStartKnob : loopEndKnob;
            knob.setValue (std::round (v * (double) (shownFrames - 1)), juce::sendNotificationSync);
        };
        addAndMakeVisible (wave);
        // round 190ih (PLAN R11 part, DF-115), FL's manual (Sampler › Drag and Drop): the sample is dragged out of the
        // waveform onto the Playlist, a channel, the Browser's targets... (as a Browser file drag; an OS file drag from
        // a window outside the main one)
        waveDrag.path = [this] { return wavePath; };
        waveDrag.handleDragged = [this] { return wave.isDraggingHandle(); };
        wave.addMouseListener (&waveDrag, false);
        waveScroll.setRangeLimits (0.0, 1.0, juce::dontSendNotification);
        waveScroll.setCurrentRange (0.0, 1.0, juce::dontSendNotification);
        waveScroll.setAutoHide (false);
        waveScroll.addListener (this);
        addAndMakeVisible (waveScroll);

        // ---- LYNX extras ----
        knob (gain, gainLabel, TR_NOOP ("Gain"), nullptr, -24.0, 24.0, 0.1, 0.0);
        gain.textFromValueFunction = [] (double v) { return (v > 0.04 ? "+" : "") + juce::String (std::abs (v) < 0.05 ? 0.0 : v, 1) + " dB"; };
        gain.valueFromTextFunction = [] (const juce::String& t) { return t.retainCharacters ("+-0123456789.,").replaceCharacter (',', '.').getDoubleValue(); };
        gain.setTooltip (tr ("Sample gain: boosts or cuts the sample's level before the channel volume (-24 to +24 dB, double-click = 0 dB)"));
        knob (attack, attackLabel, TR_NOOP ("Attack"), nullptr, 0.0, 2.0, 0.001, 0.0);
        knob (decay, decayLabel, TR_NOOP ("Decay"), nullptr, 0.0, 10.0, 0.001, 0.0);
        knob (sustain, sustainLabel, TR_NOOP ("Sustain"), nullptr, 0.0, 1.0, 0.01, 1.0);
        knob (release, releaseLabel, TR_NOOP ("Release"), nullptr, 0.0, 4.0, 0.001, 0.0);
        for (auto* k : { &attack, &decay, &release })
            k->textFromValueFunction = [] (double v) { return juce::String (v, 3) + " s"; };
        knob (cutoff, cutoffLabel, TR_NOOP ("Cutoff"), nullptr, 20.0, 20000.0, 1.0, 20000.0);
        cutoff.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v)) + " Hz"; };
        knob (resonance, resonanceLabel, TR_NOOP ("Resonance"), nullptr, 0.0, 1.0, 0.01, 0.0);
        cutoff.setSkewFactorFromMidPoint (1000.0);
        cutoff.setTooltip (tr ("Channel filter cutoff (low-pass at maximum with no resonance = off)"));
        decay.setSkewFactorFromMidPoint (0.5);
        attack.setSkewFactorFromMidPoint (0.2);
        release.setSkewFactorFromMidPoint (0.4);
        release.setTooltip (tr ("0 = the whole sample plays (one-shot), like FL's steps"));
        filterType.addItemList ({ tr ("Low-pass"), tr ("Band-pass"), tr ("High-pass"), tr ("Notch") }, 1);
        filterType.onChange = [this] { apply (&filterType); };
        addAndMakeVisible (filterType);
        filterType.getProperties().set ("lynxFlCombo", true); // FL's small "▸", the text takes the box (round 190zg)
        toggle (cut, TR_NOOP ("Cut itself"), nullptr);
        cut.setTooltip (tr ("A new note cuts the previous one (good for hi-hats and 808s)"));
        porta.setButtonText (tr ("Porta")); // (round 190xt, audit UX-channelSettings-B04: translated as the third one)
        porta.setTooltip (tr ("Portamento: the note starts from the previous note's pitch (with Cut itself, the 808 glide)"));
        porta.onClick = [this] { apply (&porta); };
        addAndMakeVisible (porta);
        modulationButton.setButtonText (tr ("Modulation (envelopes and LFOs)..."));
        modulationButton.onClick = [this] { showModulationFor (*this, engine, ref.index); };
        addAndMakeVisible (modulationButton);
        extrasLabel.setText (tr ("LYNX extras"), juce::dontSendNotification);

        // the knobs an automation clip can drive (samplerparam, issue #12): right-click = FL's parameter menu; a move
        // is a tweak (Last tweaked, automation recording)
        for (auto [slider, param] : { std::pair { &attack, (int) samplerparam::attack }, { &decay, (int) samplerparam::decay },
                                      { &sustain, (int) samplerparam::sustain }, { &release, (int) samplerparam::release },
                                      { &cutoff, (int) samplerparam::cutoff }, { &resonance, (int) samplerparam::resonance },
                                      { &regionStart, (int) samplerparam::start }, { &lengthKnob, (int) samplerparam::end } })
        {
            if (ref.index < 0) // (a Patcher node: no automation target)
                break;
            const auto target = [this, param] { return AutomationTarget { AutomationTargetKind::channelParam, ref.index, 0, param }; };
            ui::setOwnMenu (*slider);
            modring::tagSlider (*slider, target()); // (round 190ox)
            slider->onMenu = [this, slider, target] { ui::showSliderMenu (*slider, &engine, target()); };
            slider->onDragStart = [this, target] { engine.noteTweaked (target(), true); engine.controlTweakedForUndo(); };
            slider->onDragEnd = [this, target] { engine.tweakReleased (target()); };
            tweakTargets.push_back ({ slider, param });
        }

        // An audio clip's channel (live check 190ew, shot PL-x-audio-clip-channel-page-variants): FL's page has no
        // Playback box (start offset, loop points) and nothing under the waveform. A Playlist clip plays its whole
        // sample in LYNX too (SamplerInstrument clip mode skips the start offset, the loop knobs and the envelope /
        // filter / portamento of LYNX's extras), so those controls are left out of it.
        if (clipChannel)
            for (auto* hidden : std::initializer_list<juce::Component*> { &startOffsetKnob, &startOffsetLabel, &loopStartKnob, &loopStartLabel,
                                                                         &loopEndKnob, &loopEndLabel, &useLoops, &pingPong, &gain, &gainLabel,
                                                                         &attack, &attackLabel, &decay, &decayLabel, &sustain, &sustainLabel,
                                                                         &release, &releaseLabel, &cutoff, &cutoffLabel, &resonance,
                                                                         &resonanceLabel, &filterType, &cut, &porta, &modulationButton })
                hidden->setVisible (false);

        refresh();
        showLegacy();
        engine.addChangeListener (this);
        setSize (juce::roundToInt (designWidth * defaultScale), juce::roundToInt (pageHeight() * defaultScale));
        if (ref.index >= 0)
            startTimerHz (30); // the knobs follow their automation while the song plays (issue #12)
    }

    ~SettingsPanel() override
    {
        wave.removeMouseListener (&waveDrag);
        stopPreview();
        waveScroll.removeListener (this);
        engine.removeChangeListener (this);
    }

    // FL's sample display click: the channel's root note, the sample from its start offset; a second click stops it
    void previewFromDisplay()
    {
        const auto* c = current();
        if (c == nullptr || ref.index < 0)
            return;
        if (previewKey >= 0)
        {
            stopPreview();
            return;
        }
        previewKey = juce::jlimit (0, 127, c->misc.rootNote);
        previewSeen = false;
        previewFrames = 0;
        engine.sendLiveNote (ref.index, previewKey, 100.0f / 128.0f, true); // (FL's default velocity)
    }

    void stopPreview()
    {
        if (previewKey >= 0 && ref.index >= 0)
            engine.sendLiveNote (ref.index, previewKey, 0.0f, false);
        previewKey = -1;
        wave.setLocator (-1.0f);
    }

    // the locator follows the preview's voice; the preview ends with it (or ~2 s after a note that never sounded)
    void followPreview()
    {
        if (previewKey < 0)
        {
            // round 190oa (DC-15; FL 2026 What's New 21138, "a playback locator in the channel settings' sample
            // display"): the newest voice's place while the song or the keyboard plays the channel, not only its preview
            if (ref.index >= 0 && wave.isShowing())
            {
                const auto instrument = engine.getChannelInstrument (ref.index);
                const auto at = instrument != nullptr ? instrument->playPosition() : -1.0f;
                if (at != shownLocator)
                {
                    shownLocator = at;
                    wave.setLocator (at);
                }
            }
            return;
        }
        const auto instrument = engine.getChannelInstrument (ref.index);
        const auto at = instrument != nullptr ? instrument->playPosition() : -1.0f;
        ++previewFrames;
        if (at >= 0.0f)
            previewSeen = true;
        if ((previewSeen && at < 0.0f) || (! previewSeen && previewFrames > 60))
        {
            stopPreview();
            return;
        }
        wave.setLocator (at);
    }

    float shownLocator = -1.0f; // (round 190oa: the song's playback locator last shown)

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg2);
        // FL's boxes: a rounded panel with its caption on a tab at the top left (the File row has none)
        for (const auto& [area, caption, captionLeft] : groups)
        {
            const auto r = area.toFloat();
            g.setColour (theme::colour::bg3);
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (theme::colour::border);
            g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
            if (caption.isEmpty())
                continue;
            const auto h = scaled (19.0f);
            g.setFont (theme::font (juce::jlimit (10.0f, 18.0f, scaled (12.5f)), true));
            const auto w = (float) lynx::textcache::stringWidth (g.getCurrentFont(), caption) + scaled (16.0f);
            juce::Path tab;
            const auto x0 = r.getX() + scaled ((float) captionLeft);
            tab.startNewSubPath (x0, r.getY());
            tab.lineTo (x0 + w, r.getY());
            tab.lineTo (x0 + w - h * 0.45f, r.getY() + h);
            tab.lineTo (x0, r.getY() + h);
            tab.closeSubPath();
            g.setColour (theme::colour::bg4);
            g.fillPath (tab);
            g.setColour (theme::colour::textPrimary);
            g.drawText (caption, juce::Rectangle<float> (x0 + scaled (6.0f), r.getY(), w, h), juce::Justification::centredLeft, false);
        }
        // FL 2026's loop glyph between the loop START and END captions: a small ring with a tick above and below it
        // (round 190zg, FL capture ref/fl-loopglyph-x8.png; LYNX's Icon::loop read as "( )" there)
        if (! loopGlyph.isEmpty())
        {
            const auto box = loopGlyph.toFloat();
            const auto c = box.getCentre();
            const auto r = box.getWidth() * 0.3f, stroke = juce::jmax (1.0f, box.getWidth() * 0.1f);
            g.setColour (theme::colour::textSecondary);
            g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, stroke);
            const auto tick = box.getWidth() * 0.18f;
            g.fillRect (juce::Rectangle<float> (c.x - stroke * 0.5f, c.y - r - tick, stroke, tick + stroke));
            g.fillRect (juce::Rectangle<float> (c.x - stroke * 0.5f, c.y + r - stroke, stroke, tick + stroke));
        }
    }

    void resized() override
    {
        // FL's layout in its own units, scaled to the page (the whole page fits; at 1.25 it is FL's at 125 %)
        scale = juce::jmax (0.55f, juce::jmin ((float) getWidth() / (float) designWidth, (float) getHeight() / (float) pageHeight()));
        offsetX = juce::jmax (0, (getWidth() - juce::roundToInt ((float) designWidth * scale)) / 2);
        groups.clear();
        const auto captionFont = theme::font (juce::jlimit (8.0f, 13.0f, scaled (8.6f)), true);
        const auto textFont = juce::jlimit (9.0f, 17.0f, scaled (12.0f));
        std::vector<juce::Label*> captions; // (round 190zg: their fit rooms, below)
        auto place = [this, captionFont, &captions] (juce::Slider& k, juce::Label& label, int x, int y, int labelX, int labelW, int size = 34) {
            captions.push_back (&label);
            k.setBounds (R (x, y, size, size));
            label.setFont (captionFont);
            // round 190zg: a translated caption longer than its place takes a smaller size (down to 7 px) before a "…"
            // (ru "СМЕЩЕНИЕ НАЧАЛА", fr "FONDU ENCHAÎNÉ"; Theme's getLabelFont), English draws as before
            label.getProperties().set ("lynxFitFloor", 7.0f);
            label.setBounds (R (labelX, y + size - 1, labelW, 13));
        };

        // left column: File row, Content, Playback
        groups.push_back ({ R (7, 7, 268, 35), juce::String(), 0 });
        {
            removeButton.setBounds (R (243, 13, 19, 23));
            locateButton.setBounds (R (224, 13, 19, 23));
            loadButton.setBounds (R (192, 13, 32, 23));
            fileLabel.setFont (theme::font (textFont, true));
            // round 190oo (WG-13): the caption grows by what its translation needs over "File" (de "Datei" was "Da..." in
            // 24 units); the file name gives the room up. English keeps its 24 units.
            // Round 190wt (audit W3 #3): English "File" was "F..." too: the label's own border takes 10 px of the 24, so
            // the caption takes its text's width plus that border (the file name still gets at least 112 units).
            const auto fileNeeds = (lynx::textcache::stringWidth (fileLabel.getFont(), fileLabel.getText())
                                    + (float) fileLabel.getBorderSize().getLeftAndRight() + 2.0f) / scale;
            const auto fileExtra = juce::jlimit (0, 40, (int) std::ceil (fileNeeds) - 24);
            fileLabel.setBounds (R (11, 15, 24 + fileExtra, 15));
            fileName.setFont (theme::font (textFont));
            fileName.setBounds (R (38 + fileExtra, 13, 152 - fileExtra, 21));
        }
        groups.push_back ({ R (7, 50, 268, 110), tr ("Content"), 0 });
        keepOnDisk.setBounds (R (12, 75, 126, 21));
        resampleBox.setBounds (R (12, 96, 126, 21));
        loadRegionsBox.setBounds (R (140, 75, 128, 21));
        loadMarkersBox.setBounds (R (140, 96, 128, 21));
        declickLabel.setFont (theme::font (textFont));
        declickLabel.getProperties().set ("lynxFitFloor", juce::jmax (7.0f, textFont * 0.7f)); // (round 190zg: ru, after its 24 units)
        {
            // round 190oo (WG-13): ru "Режим устранения щелчков" was squeezed into 100 units; the caption takes what its
            // translation adds (up to 40 units, the list keeps 112 for "Transient (generic)"), English stays as it was
            // (round 190zg: up to 24 units, not 40: the caption takes a smaller size too, so ru's list keeps "Только выход (без
            // наложения)" whole on its one line; both shrink before either is cut)
            const auto extra = juce::jmin (24, (int) std::ceil ((float) theme::translationExtra (declickLabel.getFont(), { "Declicking mode" }) / scale));
            declickLabel.setBounds (R (14, 126, 100 + extra, 23));
            declick.setBounds (R (116 + extra, 126, 152 - extra, 23));
        }

        if (! clipChannel)
            groups.push_back ({ R (7, 168, 268, 79), tr ("Playback"), 0 });
        place (startOffsetKnob, startOffsetLabel, 26, 194, 9, 68);
        // (round 190zg: START's caption ends before the loop glyph at 121, centred under its knob as FL's: ru "НАЧАЛО" ran into it)
        place (loopStartKnob, loopStartLabel, 90, 194, 92, 29);
        place (loopEndKnob, loopEndLabel, 128, 194, 130, 30);
        loopGlyph = clipChannel ? juce::Rectangle<int>() : R (121, 227, 10, 10);
        useLoops.setBounds (R (170, 191, 122, 21));
        pingPong.setBounds (R (170, 213, 122, 21));

        // right column: Time stretching, Precomputed effects
        groups.push_back ({ R (283, 7, 268, 76), tr ("Time stretching"), 0 });
        place (stretchPitchKnob, stretchPitchLabel, 291, 33, 285, 44, 32);
        place (mulKnob, mulLabel, 333, 33, 327, 44, 32);
        place (stretch, stretchLabel, 373, 33, 367, 44, 32);
        modeLabel.setFont (theme::font (textFont, true));
        modeLabel.getProperties().set ("lynxFitFloor", juce::jmax (7.0f, textFont * 0.7f)); // (round 190zg: de / it / nl "Modus", ru "Режим")
        modeLabel.setBounds (R (410, 31, 40, 23));
        stretchMethod.setBounds (R (450, 31, 96, 23));

        groups.push_back ({ R (283, 91, 268, 156), tr ("Precomputed effects"), 49 });
        effectsTarget.setBounds (R (284, 92, 46, 18));
        removeDc.setBounds (R (288, 116, 126, 23));
        normalize.setBounds (R (288, 138, 126, 23));
        reverse.setBounds (R (288, 160, 126, 23));
        polarity.setBounds (R (416, 116, 130, 23));
        fadeStereo.setBounds (R (416, 138, 130, 23));
        swapStereo.setBounds (R (416, 160, 130, 23));
        place (regionStart, regionStartLabel, 290, 195, 280, 54);
        place (lengthKnob, lengthLabel, 332, 195, 326, 46);
        place (fadeIn, fadeInLabel, 386, 195, 383, 40);
        place (fadeOut, fadeOutLabel, 425, 195, 422, 40);
        place (crossfade, crossfadeLabel, 472, 195, 459, 60);
        place (trim, trimLabel, 511, 195, 508, 40);
        // the legacy panel over the same box (FXLegacyPanel at 284, 113)
        place (boost, boostLabel, 291, 118, 285, 46);
        place (eq, eqLabel, 333, 118, 327, 46);
        place (ringMix, ringMixLabel, 381, 118, 375, 46);
        place (ringFreq, ringFreqLabel, 421, 118, 415, 46);
        place (legacyCut, legacyCutLabel, 472, 117, 466, 46);
        place (legacyRes, legacyResLabel, 511, 117, 505, 46);
        clip.setBounds (R (287, 167, 52, 16));
        reverbType.setBounds (R (288, 199, 44, 22));
        place (reverbAmount, reverbLabel, 333, 195, 324, 52);
        place (stereoDelay, stereoDelayLabel, 381, 195, 362, 72);
        place (pogo, pogoLabel, 511, 195, 505, 46);

        // the waveform under both columns, with its scroll bar
        wave.setBounds (R (7, 255, 544, 112));
        waveScroll.setBounds (R (7, 368, 544, 14));

        // LYNX extras (FL's page has no place for them)
        if (! clipChannel)
            groups.push_back ({ R (7, 390, 544, 128), extrasLabel.getText(), 0 });
        {
            int x = 18;
            for (auto [k, label] : { std::pair { &gain, &gainLabel }, { &attack, &attackLabel }, { &decay, &decayLabel },
                                     { &sustain, &sustainLabel }, { &release, &releaseLabel }, { &cutoff, &cutoffLabel },
                                     { &resonance, &resonanceLabel } })
            {
                place (*k, *label, x, 418, x - 12, 58, 36);
                x += 58;
            }
            filterType.setBounds (R (432, 420, 110, 22));
            cut.setBounds (R (432, 446, 110, 21));
            porta.setBounds (R (432, 468, 110, 21));
            modulationButton.setBounds (R (18, 488, 260, 22));
        }
        // round 190zg: centred captions of one row keep 4 px between them: each takes a smaller size (lynxFitFloor) once it
        // is wider than the distance to its nearest shown neighbour's centre less 4 px (ru "НАЧАЛО СМП" ran into "ДЛИНА")
        for (auto* a : captions)
        {
            auto room = (float) a->getWidth();
            for (auto* b : captions)
                if (b != a && b->isVisible() && b->getY() == a->getY())
                    room = juce::jmin (room, std::abs ((float) (b->getBounds().getCentreX() - a->getBounds().getCentreX())) - 4.0f);
            a->getProperties().set ("lynxFitRoom", room);
        }
        for (auto* b : { &keepOnDisk, &resampleBox, &loadRegionsBox, &loadMarkersBox, &useLoops, &pingPong, &removeDc, &normalize, &reverse,
                         &polarity, &fadeStereo, &swapStereo, &clip, &cut, &porta })
            b->setSize (b->getWidth(), b->getHeight()); // (their text follows the LookAndFeel's toggle font, sized by height)
        repaint();
    }

    int getChannel() const noexcept { return ref.index; }

    // A sample dropped on the waveform (from the Browser or the system) replaces the channel's sample (issue #12)
    bool isInterestedInDragSource (const SourceDetails& details) override
    {
        return BrowserComponent::isBrowserDrag (details) && SampleLibrary::isSampleFile (BrowserComponent::draggedFile (details));
    }
    void itemDragEnter (const SourceDetails&) override { setDropHighlight (true); }
    void itemDragExit (const SourceDetails&) override { setDropHighlight (false); }
    void itemDropped (const SourceDetails& details) override
    {
        setDropHighlight (false);
        replaceSample (BrowserComponent::draggedFile (details));
    }
    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        return files.size() == 1 && SampleLibrary::isSampleFile (juce::File (files[0]));
    }
    void fileDragEnter (const juce::StringArray&, int, int) override { setDropHighlight (true); }
    void fileDragExit (const juce::StringArray&) override { setDropHighlight (false); }
    void filesDropped (const juce::StringArray& files, int, int) override
    {
        setDropHighlight (false);
        replaceSample (juce::File (files[0]));
    }
    void paintOverChildren (juce::Graphics& g) override
    {
        if (dropHighlight)
        {
            g.setColour (theme::colour::accent);
            g.drawRect (wave.getBounds().expanded (2), 2);
        }
    }

    // (the shot route, round 190dh: turn a control as a user would — `what`: a knob's name or a toggle's — and read the
    // channel back; true when the control exists)
    bool shotTurn (const juce::String& what, double value, bool shift = false)
    {
        refresh(); // (the engine's change message is asynchronous: the page shows the channel as a user would see it)
        shiftHeld = shift;
        const juce::ScopedValueSetter<bool> nofocus (shotDriven, true);
        auto turn = [&] (juce::Slider& s) { s.setValue (value, juce::sendNotificationSync); return true; };
        auto click = [&] (juce::Button& b) { b.setToggleState (value != 0.0, juce::dontSendNotification); b.onClick(); return true; };
        bool done = false;
        if (what == "pitch") done = turn (stretchPitchKnob);
        else if (what == "mul") done = turn (mulKnob);
        else if (what == "time") done = turn (stretch);
        else if (what == "loopStart") done = turn (loopStartKnob);
        else if (what == "loopEnd") done = turn (loopEndKnob);
        else if (what == "crossfade") done = turn (crossfade);
        else if (what == "smpStart") done = turn (regionStart);
        else if (what == "length") done = turn (lengthKnob);
        else if (what == "useLoops") done = click (useLoops);
        else if (what == "pingPong") done = click (pingPong);
        else if (what == "keepOnDisk") done = click (keepOnDisk);
        else if (what == "mode") { stretchMethod.setSelectedId ((int) value + 1, juce::sendNotificationSync); done = true; }
        else if (what == "declick") { declick.setSelectedId ((int) value + 1, juce::sendNotificationSync); done = true; }
        else if (what == "legacy") { effectsTarget.setIndex ((int) value); showLegacy(); done = true; }
        else if (what == "zoom") { wave.setView (0.25, 0.25 + value); done = true; }
        // round 190im (R11): a handle dragged on the waveform to `value` (start: region fraction; loop: file fraction)
        else if (what.startsWith ("drag") && wave.onHandleDrag != nullptr)
        {
            using H = ui::WaveformDisplay::Handle;
            const auto h = what == "dragStart" ? H::start : what == "dragLoopStart" ? H::loopStart : H::loopEnd;
            wave.onHandleDrag (h, value, shift);
            done = true;
        }
        shiftHeld = false;
        refresh();
        return done;
    }
    bool shotLegacyShown() const { return boost.isVisible() && ! removeDc.isVisible(); }
    juce::String handleProbeForShot (const juce::String& name) const
    {
        using H = ui::WaveformDisplay::Handle;
        const auto h = name == "Start" ? H::start : name == "LoopStart" ? H::loopStart : H::loopEnd;
        const auto x = wave.handleXForSnapshot (h);
        if (x < 0.0f)
            return "none";
        const auto got = wave.handleAt ({ x + 1.0f, (float) wave.getHeight() * 0.25f });
        return got == H::start ? "start" : got == H::loopStart ? "loopStart" : got == H::loopEnd ? "loopEnd" : "none";
    }
    bool shotEnabled (const juce::String& what) const
    {
        return what == "keepOnDisk"    ? keepOnDisk.isEnabled()
               : what == "loopStart"   ? loopStartKnob.isEnabled()
               : what == "resample"    ? resampleBox.isEnabled()
               : what == "loadRegions" ? loadRegionsBox.isEnabled()
               : what == "loadMarkers" ? loadMarkersBox.isEnabled()
                                       : false;
    }
    juce::String shotText (const juce::String& what)
    {
        if (what == "mulText")
            return mulKnob.getTextFromValue (mulKnob.getValue());
        if (what == "corner")
            return wave.getCornerText();
        if (what == "waveHint")
            return wave.getTooltip();
        return {};
    }
    double shotScrollStart() const { return waveScroll.getCurrentRangeStart(); }
    juce::String shotModeText() const { return stretchMethod.getText(); }

private:
    int pageHeight() const noexcept { return clipChannel ? clipDesignHeight : designHeight; }

    juce::Rectangle<int> R (int x, int y, int w, int h) const
    {
        return { offsetX + juce::roundToInt ((float) x * scale), juce::roundToInt ((float) y * scale), juce::roundToInt ((float) w * scale),
                 juce::roundToInt ((float) h * scale) };
    }
    float scaled (float v) const noexcept { return v * scale; }

    void toggle (juce::ToggleButton& b, const char* text, const char* hint)
    {
        b.setButtonText (tr (text));
        if (hint != nullptr)
            b.setTooltip (tr (hint));
        b.onClick = [this, &b] { apply (&b); };
        addAndMakeVisible (b);
    }

    void knob (juce::Slider& s, juce::Label& label, const char* name, const char* hint, double lo, double hi, double step, double def)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setPopupDisplayEnabled (true, true, this);
        s.setRange (lo, hi, step);
        s.setValue (def, juce::dontSendNotification);
        s.setDoubleClickReturnValue (true, def);
        if (hint != nullptr)
            s.setTooltip (tr (hint));
        s.onValueChange = [this, &s] { apply (&s); };
        label.setText (tr (name).toUpperCase(), juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centredTop);
        label.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        label.setInterceptsMouseClicks (false, false);
        label.setBorderSize ({});
        addAndMakeVisible (s);
        addAndMakeVisible (label);
    }

    // FL's EffectsTargetSelect: cell 1 shows the legacy panel over the effects (FUN_0060a270 on FXLegacyPanel)
    void showLegacy()
    {
        const auto legacy = effectsTarget.getIndex() == 1;
        for (juce::Component* c : std::initializer_list<juce::Component*> { &removeDc, &normalize, &reverse, &polarity, &fadeStereo, &swapStereo, &regionStart,
                                                                           &regionStartLabel, &lengthKnob, &lengthLabel, &fadeIn, &fadeInLabel, &fadeOut,
                                                                           &fadeOutLabel, &crossfade, &crossfadeLabel, &trim, &trimLabel })
            c->setVisible (! legacy);
        for (juce::Component* c : std::initializer_list<juce::Component*> { &boost, &boostLabel, &eq, &eqLabel, &ringMix, &ringMixLabel, &ringFreq, &ringFreqLabel,
                                                                           &legacyCut, &legacyCutLabel, &legacyRes, &legacyResLabel, &reverbAmount, &reverbLabel,
                                                                           &stereoDelay, &stereoDelayLabel, &pogo, &pogoLabel, &reverbType, &clip })
            c->setVisible (legacy);
    }

    void scrollBarMoved (juce::ScrollBar*, double start) override
    {
        const auto width = wave.getViewEnd() - wave.getViewStart();
        wave.setView (start, start + width);
    }

    void setDropHighlight (bool on)
    {
        if (dropHighlight != on)
        {
            dropHighlight = on;
            repaint (wave.getBounds().expanded (4));
        }
    }

    // the new sample plays with the same settings; slices of the old one no longer apply, the channel takes its name;
    // loop points set on the old one go with it
    void replaceSample (const juce::File& file)
    {
        if (current() == nullptr || ! file.existsAsFile())
            return;
        if (engine.getSampleLibrary().load (file.getFullPathName()) == nullptr)
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Sample"), tr ("Could not read {0}", { file.getFileName() }));
            return;
        }
        ref.edit (engine, [path = file.getFullPathName().toStdString(), name = file.getFileNameWithoutExtension().toStdString()] (ChannelDef& d) {
            d.samplePath = path;
            d.zones.clear();
            d.sampler.slices.clear();
            d.sampler.loopStart = d.sampler.loopEnd = -1;
            d.name = name;
        });
        samplehistory::add (file.getFullPathName().toStdString()); // (FL: every sample a sampler loads)
    }

    // FL's Load button [OpenBtnClick 0xf68f20]: the sample file dialog
    void chooseSample()
    {
        const auto* c = current();
        const juce::File now (c != nullptr ? lynx::utf8text::toJuce (c->samplePath) : juce::String());
        sampleChooser = lynx::ui::makeFileChooser (tr ("Load sample file..."), now.existsAsFile() ? now : juce::File(),
                                                   lynx::sampleFileWildcard());
        lynx::ui::launchChooser (sampleChooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                 [safe = juce::Component::SafePointer<SettingsPanel> (this)] (const juce::FileChooser& fc) {
                                     if (safe != nullptr && fc.getResult() != juce::File())
                                         safe->replaceSample (fc.getResult());
                                 });
    }

    // FL's right-click on Load [WAVFileNameListMenuPopup 0x121afb0]: caption "Sample history", then the samples loaded
    // (newest first, by name); a click loads one into this channel
    juce::PopupMenu sampleHistoryMenu()
    {
        juce::PopupMenu menu;
        const auto& paths = samplehistory::list();
        if (paths.empty())
            return menu;
        menu.addSectionHeader (tr ("Sample history"));
        for (const auto& p : paths)
        {
            const juce::File file (lynx::utf8text::toJuce (p));
            menu.addItem (file.getFileName(), [safe = juce::Component::SafePointer<SettingsPanel> (this), file] {
                if (safe != nullptr)
                    if (const auto* c = safe->current(); c != nullptr && c->samplePath != file.getFullPathName().toStdString())
                        safe->replaceSample (file);
            });
        }
        return menu;
    }
    void showSampleHistory()
    {
        auto menu = sampleHistoryMenu();
        if (menu.getNumItems() > 0)
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&loadButton));
    }

    // FL's Remove sample [RemoveBtnClick 0xf667a0]: one undo step "remove channel sample", only with a sample
    void removeSample()
    {
        const auto* c = current();
        if (c == nullptr || (c->samplePath.empty() && c->zones.empty()))
            return;
        stopPreview();
        // (live check 190ew CTL-4: FL also renames the channel "Sampler", without asking)
        ref.edit (engine, [] (ChannelDef& d) { samplerpage::removeSample (d); });
    }

    // FL's waveform menu (live check 190ew SMP-7, samplerpage::waveMenu): the items LYNX performs, in FL's order and groups
    juce::PopupMenu waveMenu()
    {
        juce::PopupMenu menu;
        const auto* c = current();
        if (c == nullptr)
            return menu;
        const auto sample = sampleOf (*c);
        const juce::File file (lynx::utf8text::toJuce (c->samplePath));
        const auto has = sample != nullptr && sample->frames() > 0;
        auto pendingLine = false;
        for (const auto& e : samplerpage::waveMenu())
        {
            if (e.text == nullptr)
            {
                pendingLine = menu.getNumItems() > 0;
                continue;
            }
            if (! e.have)
                continue;
            if (pendingLine)
                menu.addSeparator();
            pendingLine = false;
            const juce::String key (e.text);
            const auto text = tr (e.text) + (juce::String (e.shortcut).isNotEmpty() ? "\t" + juce::String (e.shortcut) : juce::String());
            auto safe = juce::Component::SafePointer<SettingsPanel> (this);
            if (key == "Reload")
                menu.addItem (text, file.existsAsFile(), false, [safe, path = lynx::utf8text::toJuce (c->samplePath)] {
                    if (safe == nullptr)
                        return;
                    // round 190tm (QUEUE 0.1.33 item 91): FL 2026's Reload reads the file from disk again and keeps the channel's
                    // settings (live check 12-01: a WAV changed on disk, Reload, the new audio with Reverse and the knobs as
                    // they were). Forgetting the library's copy was not enough: the rack build kept the sampler instrument (its
                    // path unchanged) and with it the old audio. Round 190tg's reloadSampleEverywhere makes every channel that
                    // plays the file a new instrument in the next rack build (glitch-free, like any rack change). LYNX keeps
                    // one copy per file, so the other channels on the same file (FL: each channel keeps its own copy until its
                    // own Reload) take the new audio too: what plays, exports and draws stays one and the same.
                    bool araKept = false;
                    safe->engine.getSampleLibrary().forget (path);
                    safe->engine.reloadSampleEverywhere (path, araKept);
                    if (auto* waves = ui::WaveformCache::getInstanceWithoutCreating())
                        waves->forget (path); // (the Playlist's audio clips and the page draw the new waveform)
                    safe->refresh();
                    safe->repaint();
                });
            else if (key == "Save as...")
                menu.addItem (text, has, false, [safe] { if (safe != nullptr) safe->saveSampleAs(); });
            else if (key == "Locate file")
                menu.addItem (text, file.existsAsFile(), false, [file] { file.revealToUser(); });
            else if (key == "Copy audio to clipboard")
                menu.addItem (text, has, false, [sample] {
                    audioedit::Audio a;
                    a.sampleRate = sample->sampleRate;
                    a.channels.emplace_back (sample->leftData(), sample->leftData() + sample->frames());
                    if (sample->isStereo())
                        a.channels.emplace_back (sample->rightData(), sample->rightData() + sample->frames());
                    audioclipboard::editor() = std::move (a);
                });
            else if (key == "Paste audio from clipboard")
                menu.addItem (text, audioclipboard::hasAudio(), false, [safe] {
                    const auto wav = audioclipboard::wav();
                    if (safe == nullptr || wav.empty())
                        return;
                    // (FL loads the clipboard's audio as the channel's sample: LYNX writes it to the clipboard files first)
                    const auto saved = audioclipboard::save ("Audio clipboard", ".wav", wav.data(), wav.size());
                    if (saved.existsAsFile())
                        safe->replaceSample (saved);
                });
            else if (key == "Edit in audio editor")
                menu.addItem (text, has && ref.index >= 0, false, [safe] {
                    if (safe != nullptr)
                        openAudioEditorForChannel (safe->engine, safe->ref.index);
                });
            else if (key == "Open in new sampler channel" || key == "Open in new Fruity Granulizer channel" || key == "Open in new Fruity Slicer channel"
                     || key == "Open in new Slicex channel")
            {
                const auto kind = key == "Open in new sampler channel"            ? InstrumentKind::sampler
                                  : key == "Open in new Fruity Granulizer channel" ? InstrumentKind::granulizer
                                  : key == "Open in new Fruity Slicer channel"     ? InstrumentKind::fruityslicer
                                                                                   : InstrumentKind::slicex;
                menu.addItem (text, file.existsAsFile() && openInNewChannelHandler() != nullptr, false, [file, kind] {
                    if (openInNewChannelHandler())
                        openInNewChannelHandler() (file, kind);
                });
            }
            else if (key == "Edit in pitch corrector" || key == "Edit in time warper") // (round 190gw)
                menu.addItem (text, has && file.existsAsFile(), false, [safe, file, kind = key == "Edit in pitch corrector" ? EffectKind::newtone : EffectKind::newtime] {
                    if (safe != nullptr)
                        openSampleInMasterEditor (safe->engine, kind, file.getFullPathName().toStdString());
                });
            else if (key == "Spectrum view" || key == "Multichannel waveform view") // (round 190gw: FL's global view switches)
            {
                const auto spectrum = key == "Spectrum view";
                auto& views = samplerpage::waveViews();
                menu.addItem (text, true, spectrum ? views.spectrum : views.multichannel, [safe, spectrum] {
                    auto& v = samplerpage::waveViews();
                    (spectrum ? v.spectrum : v.multichannel) = ! (spectrum ? v.spectrum : v.multichannel);
                    if (safe != nullptr)
                        safe->wave.repaint();
                    if (EditorGlobals::get().onOptionsChanged) // (kept in the UI settings)
                        EditorGlobals::get().onOptionsChanged();
                });
            }
            else if (key == "Get properties")
            {
                if (fileProperties) // (FL: Explorer's Properties of the sample's file; no such window on the other systems)
                    menu.addItem (text, file.existsAsFile(), false, [file] { showFileProperties (file); });
            }
            else if (key == "Detect tempo")
                menu.addItem (text, has, false, [safe, sample] {
                    if (safe == nullptr)
                        return;
                    const auto* ch = safe->current();
                    ui::TempoDetectionRequest r;
                    r.name = ch != nullptr ? lynx::utf8text::toJuce (ch->name) : juce::String();
                    r.sample = sample;
                    r.projectBpm = safe->engine.getSong().bpm;
                    r.hasTempoInfo = sample->acidBeats > 0.0f;
                    // (the tempo picked: the sample lasts that many beats, TIME on the page; no tempo: TIME off)
                    r.apply = [safe] (double beats) {
                        if (safe != nullptr)
                            safe->ref.edit (safe->engine, [beats] (ChannelDef& d) { samplerpage::setStretchTime (d.sampler, (float) beats); });
                    };
                    ui::showTempoDetectionDialog (std::move (r));
                });
        }
        return menu;
    }

    void saveSampleAs()
    {
        const auto* c = current();
        const auto sample = c != nullptr ? sampleOf (*c) : nullptr;
        if (sample == nullptr)
            return;
        const juce::File now (lynx::utf8text::toJuce (c->samplePath));
        sampleChooser = lynx::ui::makeFileChooser (tr ("Save as..."), now.getParentDirectory().getChildFile (now.getFileNameWithoutExtension() + ".wav"), "*.wav");
        lynx::ui::launchChooser (sampleChooser, juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                                    | juce::FileBrowserComponent::warnAboutOverwriting,
                                 [sample] (const juce::FileChooser& fc) {
                                     auto target = fc.getResult();
                                     if (target == juce::File())
                                         return;
                                     audioedit::Document doc;
                                     doc.audio.sampleRate = sample->sampleRate;
                                     doc.audio.channels.emplace_back (sample->leftData(), sample->leftData() + sample->frames());
                                     if (sample->isStereo())
                                         doc.audio.channels.emplace_back (sample->rightData(), sample->rightData() + sample->frames());
                                     doc.loopStart = sample->loopStart;
                                     doc.loopEnd = sample->loopEnd;
                                     const auto format = sample->floatData || sample->bitsPerSample > 24 ? audioedit::WavFormat::float32
                                                         : sample->bitsPerSample > 16                    ? audioedit::WavFormat::int24
                                                                                                         : audioedit::WavFormat::int16;
                                     const auto bytes = audioedit::encodeWav (doc, format);
                                     safewrite::replaceWithData (target.withFileExtension ("wav"), bytes.data(), bytes.size());
                                 });
    }

public:
    juce::PopupMenu waveMenuForShot() { return waveMenu(); }
    // (the shot route: the history menu without showing it, and the row's buttons)
    juce::PopupMenu sampleHistoryMenuForShot() { return sampleHistoryMenu(); }
    void pressFileRow (int button)
    {
        if (button == 0 || button == 1)
            loadButton.onWheel (button == 0 ? -1 : 1);
        else if (button == 2)
            locateButton.onClick();
        else if (button == 3)
            removeSample();
    }

private:
    const ChannelDef* current() const
    {
        return ref.get (engine);
    }

    // the channel's sample as the loop knobs see it (frames and the file's own loop); none for a multi-sample channel
    std::shared_ptr<const SampleData> sampleOf (const ChannelDef& c) const
    {
        if (c.samplePath.empty() || ! c.zones.empty())
            return nullptr;
        return engine.getSampleLibrary().load (lynx::utf8text::toJuce (c.samplePath));
    }

    void refresh()
    {
        const auto* c = current();
        if (c == nullptr)
            return;
        const auto& s = c->sampler;
        const juce::ScopedValueSetter<bool> guard (updating, true);
        const auto sample = sampleOf (*c);
        const auto frames = sample != nullptr ? (std::int64_t) sample->frames() : 0;
        // Content (live check 190ew SMP-1 / SMP-2: all greyed without a sample; Resample at the project's rate, Load
        // regions / Load slice markers without regions / slice markers in the file)
        const auto hasSample = sample != nullptr;
        keepOnDisk.setToggleState (s.keepOnDisk, juce::dontSendNotification);
        keepOnDisk.setEnabled (hasSample && samplerpage::keepOnDiskAvailable (s, sample->loopStart >= 0 && sample->loopEnd > sample->loopStart));
        resampleBox.setEnabled (samplerpage::resampleAvailable (hasSample, hasSample ? sample->sampleRate : 0.0, engine.getTransport().sampleRate.load()));
        loadRegionsBox.setEnabled (samplerpage::loadRegionsAvailable (hasSample, hasSample && ! sample->markerStarts.empty()));
        loadMarkersBox.setEnabled (samplerpage::loadSliceMarkersAvailable (hasSample, hasSample && sample->sliceMarkers > 0));
        resampleBox.setToggleState (s.resampleOnLoad, juce::dontSendNotification);
        loadRegionsBox.setToggleState (s.loadRegions, juce::dontSendNotification);
        loadMarkersBox.setToggleState (s.loadSliceMarkers, juce::dontSendNotification);
        declick.setSelectedId (juce::jlimit (0, 5, s.declickMode) + 1, juce::dontSendNotification);
        // Playback
        startOffsetKnob.setValue (s.startOffset, juce::dontSendNotification);
        useLoops.setToggleState (s.useLoopPoints, juce::dontSendNotification);
        pingPong.setToggleState (s.precompute.pingPong, juce::dontSendNotification);
        loopStartKnob.setEnabled (frames > 1);
        loopEndKnob.setEnabled (frames > 1);
        shownFileLoop = { sample != nullptr ? sample->loopStart : -1, sample != nullptr ? sample->loopEnd : -1 };
        shownFrames = frames;
        if (frames > 1)
        {
            loopStartKnob.setRange (0.0, (double) (frames - 1), 1.0);
            loopEndKnob.setRange (0.0, (double) (frames - 1), 1.0);
            const auto [a, b] = samplerpage::shownLoop (s, shownFileLoop.first, shownFileLoop.second);
            loopStartKnob.setValue ((double) juce::jmax<std::int64_t> (0, a), juce::dontSendNotification);
            loopEndKnob.setValue ((double) (b >= 0 ? b : frames - 1), juce::dontSendNotification);
            loopStartKnob.setDoubleClickReturnValue (false, 0.0);
            loopEndKnob.setDoubleClickReturnValue (false, 0.0);
            wave.setLoop (a >= 0 && s.useLoopPoints ? (float) a / (float) (frames - 1) : -1.0f, b >= 0 && s.useLoopPoints ? (float) b / (float) (frames - 1) : -1.0f);
        }
        else
            wave.setLoop (-1.0f, -1.0f);
        // round 190ey (live check 190ew SMP-7 / SMP-7b): FL's bit-depth box, and its summary as the waveform's hint
        if (hasSample)
        {
            const auto bits = samplerpage::bitDepthShown (sample->bitsPerSample, s.precompute.any());
            wave.setCornerText (bits > 0 ? juce::String (bits) : juce::String());
            wave.setTooltip (juce::String (samplerpage::sampleSummary (sample->sampleRate, sample->floatData && ! s.precompute.any() ? sample->bitsPerSample : bits,
                                                                       sample->floatData || s.precompute.any(), sample->isStereo(),
                                                                       (double) frames / juce::jmax (1.0, sample->sampleRate), sample->isMapped())));
        }
        else
        {
            wave.setCornerText ({});
            wave.setTooltip (tr ("Waveform") + " - " + tr ("click: preview the sample; mouse wheel: zoom"));
        }
        // Time stretching
        stretchPitchKnob.setValue (s.flStretchPitch, juce::dontSendNotification);
        mulKnob.setValue (s.stretchMul, juce::dontSendNotification);
        stretch.setValue (samplerpage::stretchTime (s), juce::dontSendNotification);
        stretchMethod.setSelectedId (samplerpage::modeIndex (s) + 1, juce::dontSendNotification);
        // Precomputed effects
        const auto& p = s.precompute;
        removeDc.setToggleState (p.removeDc, juce::dontSendNotification);
        normalize.setToggleState (p.normalize, juce::dontSendNotification);
        reverse.setToggleState (s.reverse, juce::dontSendNotification);
        polarity.setToggleState (p.reversePolarity, juce::dontSendNotification);
        fadeStereo.setToggleState (p.fadeStereo, juce::dontSendNotification);
        swapStereo.setToggleState (p.swapStereo, juce::dontSendNotification);
        regionStart.setValue (s.regionStart, juce::dontSendNotification);
        lengthKnob.setValue (samplerpage::lengthOf (s), juce::dontSendNotification);
        fadeIn.setValue (p.fadeIn, juce::dontSendNotification);
        fadeOut.setValue (p.fadeOut, juce::dontSendNotification);
        // (a value over FL's knob range from an old project shows at the end of a range that holds it)
        crossfade.setRange (0.0, juce::jmax (1024.0, (double) p.crossfade), 1.0);
        crossfade.setValue (p.crossfade, juce::dontSendNotification);
        trim.setRange (0.0, juce::jmax (256.0, (double) p.trim), 1.0);
        trim.setValue (p.trim, juce::dontSendNotification);
        boost.setValue (p.boost, juce::dontSendNotification);
        eq.setValue (p.eq, juce::dontSendNotification);
        ringMix.setValue (p.ringMix, juce::dontSendNotification);
        ringFreq.setValue (p.ringFreq, juce::dontSendNotification);
        legacyCut.setValue (p.cutoff, juce::dontSendNotification);
        legacyRes.setValue (p.resonance, juce::dontSendNotification);
        reverbAmount.setValue (p.reverb, juce::dontSendNotification);
        reverbType.setSelectedId (p.reverbType == 0 ? 1 : 2, juce::dontSendNotification);
        stereoDelay.setValue (p.stereoDelay, juce::dontSendNotification);
        pogo.setValue (p.pogo, juce::dontSendNotification);
        clip.setToggleState (p.clip, juce::dontSendNotification);
        // LYNX extras
        gain.setValue (s.gainDb, juce::dontSendNotification);
        attack.setValue (s.attack, juce::dontSendNotification);
        decay.setValue (s.decay, juce::dontSendNotification);
        sustain.setValue (s.sustain, juce::dontSendNotification);
        release.setValue (s.release, juce::dontSendNotification);
        cutoff.setValue (s.cutoff, juce::dontSendNotification);
        resonance.setValue (s.resonance, juce::dontSendNotification);
        filterType.setSelectedId (s.filterType + 1, juce::dontSendNotification);
        cut.setToggleState (channelCutsItself (*c), juce::dontSendNotification); // (issue #68: the rack menu's state too)
        porta.setToggleState (s.porta, juce::dontSendNotification);
        showAutomation (true);

        const auto path = lynx::utf8text::toJuce ((c->samplePath.empty() && ! c->zones.empty() ? c->zones.front().path : c->samplePath));
        fileName.setText (juce::File (path).getFileName(), juce::dontSendNotification); // (FL: the name, the path's end)
        fileName.setTooltip (path);
        locateButton.setEnabled (! c->samplePath.empty());
        removeButton.setEnabled (! c->samplePath.empty() || ! c->zones.empty());
        wave.setFile (path, [&e = engine, path] { return e.getSampleLibrary().load (path); });
        wavePath = path;
        wave.setRegion (s.regionStart, s.regionEnd);
        wave.setReversed (s.reverse);
        wave.setStartOffset (s.startOffset); // round 190w (FL dims the region before it)

        if (auto* w = findParentComponentOfClass<juce::DocumentWindow>())
            w->setName (tr ("Sampler settings - {0}", { lynx::utf8text::toJuce (c->name) })
                        + (c->zones.empty() ? juce::String() : tr (" (multi-sample: {0} zones)", { juce::String ((int) c->zones.size()) })));
    }

    // The knobs an automation drives show its value while the song plays, as in FL (issue #12); a knob held by the
    // mouse shows the hand's value. `force`: after refresh() put the Song's values back.
    void showAutomation (bool force)
    {
        const auto* c = current();
        if (c == nullptr || ref.index < 0)
            return;
        const auto& shown = engine.getAutomationDisplay();
        if (! force && shown.getGeneration() == shownGeneration)
            return;
        shownGeneration = shown.getGeneration();
        if (! force && automatedShown.empty() && ! shown.any())
            return;

        std::vector<juce::Slider*> now;
        const juce::ScopedValueSetter<bool> guard (updating, true);
        auto shownSettings = c->sampler; // (the region as the automation has it: LENGTH is relative to SMP START)
        for (const auto& [slider, param] : tweakTargets)
            if (const auto v = shown.valueOf ({ AutomationTargetKind::channelParam, ref.index, 0, param }))
                samplerparam::set (shownSettings, param, *v);
        for (const auto& [slider, param] : tweakTargets)
        {
            if (slider->isMouseButtonDown())
                continue;
            const auto v = shown.valueOf ({ AutomationTargetKind::channelParam, ref.index, 0, param });
            const auto was = std::find (automatedShown.begin(), automatedShown.end(), slider) != automatedShown.end();
            const auto value = [&] (const SamplerSettings& s) {
                return param == samplerparam::end ? (double) samplerpage::lengthOf (s) : (double) samplerparam::toNatural (param, samplerparam::get (s, param));
            };
            if (v)
            {
                slider->setValue (value (shownSettings), juce::dontSendNotification);
                now.push_back (slider);
            }
            else if (was && ! force)
                slider->setValue (value (c->sampler), juce::dontSendNotification);
        }
        automatedShown = std::move (now);
        wave.setRegion (shownSettings.regionStart, shownSettings.regionEnd);
    }

    void timerCallback() override
    {
        if (isShowing())
            showAutomation (false);
        followPreview();
    }

    // One control changed (`changed`): its law applied to the channel's sampler settings (core/SamplerPage.h), one edit
    void apply (juce::Component* changed)
    {
        const auto* c = current();
        if (updating || c == nullptr)
            return;
        auto s = c->sampler;
        const auto& old = c->sampler;
        bool cutOn = channelCutsItself (*c), cutChanged = false;
        auto value = [] (juce::Component* k) { return static_cast<juce::Slider*> (k)->getValue(); };
        auto on = [] (juce::Component* b) { return static_cast<juce::Button*> (b)->getToggleState(); };
        auto& p = s.precompute;

        if (changed == &keepOnDisk) s.keepOnDisk = on (changed);
        else if (changed == &resampleBox) s.resampleOnLoad = on (changed);
        else if (changed == &loadRegionsBox) s.loadRegions = on (changed);
        else if (changed == &loadMarkersBox) s.loadSliceMarkers = on (changed);
        else if (changed == &declick) s.declickMode = juce::jlimit (0, 5, declick.getSelectedId() - 1);
        else if (changed == &startOffsetKnob) s.startOffset = (float) value (changed);
        else if (changed == &loopStartKnob || changed == &loopEndKnob)
        {
            const auto keep = shiftHeld || (! shotDriven && juce::ModifierKeys::currentModifiers.isShiftDown()); // (FL: Shift moves the loop)
            if (changed == &loopStartKnob)
                samplerpage::setLoopStart (s, (std::int64_t) std::llround (value (changed)), shownFrames, shownFileLoop.first, shownFileLoop.second, keep);
            else
                samplerpage::setLoopEnd (s, (std::int64_t) std::llround (value (changed)), shownFrames, shownFileLoop.first, shownFileLoop.second, keep);
        }
        else if (changed == &useLoops)
        {
            s.useLoopPoints = on (changed);
            // FL's LoopBoxClick 0xf67f70: switching loop points on makes the channel cut itself (FUN_00feaaf0)
            if (s.useLoopPoints && ! cutOn && ref.index >= 0)
                cutOn = cutChanged = true;
        }
        else if (changed == &pingPong) p.pingPong = on (changed);
        else if (changed == &stretchPitchKnob) // (round 190ud: FL switches Resample to Auto when the drag ends)
            samplerpage::turnStretchPitch (s, juce::roundToInt (value (changed)), ! stretchPitchKnob.isMouseButtonDown());
        else if (changed == &stretchPitchRelease)
            samplerpage::releaseStretchPitch (s);
        else if (changed == &mulKnob)
        {
            const auto sample = sampleOf (*c);
            const auto beats = sample != nullptr && sample->sampleRate > 0.0
                                   ? (double) sample->frames() / sample->sampleRate * engine.getSong().bpm / 60.0 : 0.0;
            samplerpage::setStretchMul (s, juce::roundToInt (value (changed)), beats);
        }
        else if (changed == &stretch) samplerpage::setStretchTime (s, (float) value (changed));
        else if (changed == &stretchMethod) samplerpage::selectMode (s, stretchMethod.getSelectedId() - 1);
        else if (changed == &removeDc) p.removeDc = on (changed);
        else if (changed == &normalize) p.normalize = on (changed);
        else if (changed == &reverse) s.reverse = on (changed);
        else if (changed == &polarity) p.reversePolarity = on (changed);
        else if (changed == &fadeStereo) p.fadeStereo = on (changed);
        else if (changed == &swapStereo) p.swapStereo = on (changed);
        else if (changed == &regionStart) samplerpage::setSmpStart (s, (float) value (changed));
        else if (changed == &lengthKnob) samplerpage::setLength (s, (float) value (changed));
        else if (changed == &fadeIn) p.fadeIn = juce::roundToInt (value (changed));
        else if (changed == &fadeOut) p.fadeOut = juce::roundToInt (value (changed));
        else if (changed == &crossfade)
        {
            const auto loopsBefore = s.useLoopPoints;
            // (live check 190ew SMP-4: on a loopless sample FL also sets END to the sample's end)
            samplerpage::turnCrossfade (s, juce::roundToInt (value (changed)), shownFrames, shownFileLoop.first, shownFileLoop.second);
            // (FL ticks "Use loop points" the way a click does, so the channel cuts itself as with the click)
            if (s.useLoopPoints && ! loopsBefore && ! cutOn && ref.index >= 0)
                cutOn = cutChanged = true;
        }
        else if (changed == &trim) p.trim = juce::roundToInt (value (changed));
        else if (changed == &boost) p.boost = juce::roundToInt (value (changed));
        else if (changed == &eq) p.eq = juce::roundToInt (value (changed));
        else if (changed == &ringMix) p.ringMix = juce::roundToInt (value (changed));
        else if (changed == &ringFreq) p.ringFreq = juce::roundToInt (value (changed));
        else if (changed == &legacyCut) p.cutoff = juce::roundToInt (value (changed));
        else if (changed == &legacyRes) p.resonance = juce::roundToInt (value (changed));
        else if (changed == &reverbAmount) p.reverb = juce::roundToInt (value (changed));
        else if (changed == &reverbType) p.reverbType = reverbType.getSelectedId() == 1 ? 0 : 1;
        else if (changed == &stereoDelay) p.stereoDelay = juce::roundToInt (value (changed));
        else if (changed == &pogo) p.pogo = juce::roundToInt (value (changed));
        else if (changed == &clip) p.clip = on (changed);
        else if (changed == &gain) s.gainDb = std::abs (value (changed)) < 0.05 ? 0.0f : (float) value (changed);
        else if (changed == &attack) s.attack = (float) value (changed);
        else if (changed == &decay) s.decay = (float) value (changed);
        else if (changed == &sustain) s.sustain = (float) value (changed);
        else if (changed == &release) s.release = (float) value (changed);
        else if (changed == &cutoff) s.cutoff = (float) value (changed);
        else if (changed == &resonance) s.resonance = (float) value (changed);
        else if (changed == &filterType) s.filterType = juce::jlimit (0, 3, filterType.getSelectedId() - 1);
        else if (changed == &cut)
        {
            cutOn = on (changed);
            cutChanged = cutOn != channelCutsItself (*c); // (issue #68: the rack menu's cut-itself too)
        }
        else if (changed == &porta) s.porta = on (changed);
        else
            return;

        // leaving Beats (or Resample): an imported clip's offline transposition moves to the Pitch knob, which the other
        // modes apply in real time, so the sample stays at its pitch
        s.moveBakedPitchToKnob();
        bool dropFlmVoice = false;
        {
            // an ADSR edited by hand replaces FL's imported volume envelope (and FL Studio Mobile's pad envelope, round
            // 190bs); so does an edited envelope or filter for FL's whole sampler voice (REA_rodada76)
            auto moved = [] (float a, float b) { return std::abs (a - b) > 1.0e-4f; };
            const auto adsr = moved (s.attack, old.attack) || moved (s.decay, old.decay) || moved (s.sustain, old.sustain) || moved (s.release, old.release);
            if (adsr)
            {
                s.flVolumeEnvelope.clear();
                s.flmPad.clear();
                dropFlmVoice = flmdw::isChannel (*c); // and FL Studio Mobile's DW Sampler voice (round 190de)
            }
            if (adsr || moved (s.cutoff, old.cutoff) || moved (s.resonance, old.resonance) || s.filterType != old.filterType)
                s.flChannel.clear();
        }
        if (cutChanged)
            s.cut = cutOn;
        if (s == old && ! cutChanged)
            return;

        const auto before = old;
        ref.edit (engine, [s, cutChanged, cutOn, dropFlmVoice, index = ref.index] (ChannelDef& channelDef) {
            channelDef.sampler = s;
            if (dropFlmVoice) // (the Sampler's own voice from now on: the module's values go, its zones stay)
                channelDef.modelParams.clear();
            if (cutChanged)
                setChannelCutsItself (channelDef, index, cutOn);
        });
        for (const auto& [slider, param] : tweakTargets)
            if (std::abs (samplerparam::get (before, param) - samplerparam::get (s, param)) > 1.0e-6f)
            {
                engine.noteTweaked ({ AutomationTargetKind::channelParam, ref.index, 0, param });
                engine.controlTweakedForUndo(); // (round 190mv, DF-134)
            }
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        if (current() == nullptr) // channel removed
        {
            if (auto* w = findParentComponentOfClass<juce::DocumentWindow>())
                juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<juce::DocumentWindow> (w)] {
                    if (safe != nullptr)
                        safe->closeButtonPressed();
                });
            return;
        }

        refresh();
    }

    AudioEngine& engine;
    ChannelRef ref;
    bool updating = false, shiftHeld = false, shotDriven = false;
    float scale = 1.0f;
    int offsetX = 0;
    struct Group
    {
        juce::Rectangle<int> area;
        juce::String caption;
        int captionLeft;
    };
    std::vector<Group> groups;
    juce::Rectangle<int> loopGlyph;
    bool clipChannel = false; // an audio clip's channel: FL's audio clip page (no Playback box, no LYNX extras)

    // FL's TIME knob menu (r168s c_f20): (none), Autodetect, Project tempo, 1 beat, 2 beats, 1 bar, 2 bars, 3 bars, 4 bars
    struct StretchMenu final : juce::MouseListener
    {
        explicit StretchMenu (SettingsPanel& p) : panel (p) {}
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu())
                panel.showStretchMenu();
        }
        SettingsPanel& panel;
    } stretchMenu { *this };

    void showStretchMenu()
    {
        const auto* c = current();
        if (c == nullptr)
            return;
        const auto& song = engine.getSong();
        const auto sample = engine.getSampleLibrary().load (lynx::utf8text::toJuce (c->samplePath));
        const auto now = samplerpage::stretchTime (c->sampler);
        auto set = [this] (float beats) { ref.edit (engine, [beats] (ChannelDef& d) { samplerpage::setStretchTime (d.sampler, beats); }); };
        juce::PopupMenu m;
        m.addItem (tr ("(none)"), true, now <= 0.0f, [set] { set (0.0f); });
        m.addItem (tr ("Autodetect"), sample != nullptr, false, [set, sample, bpm = song.bpm] { set (tempodetect::fitBeatsOf (sample.get(), bpm)); });
        const auto atTempo = sample != nullptr && sample->sampleRate > 0.0 ? (float) ((double) sample->frames() / sample->sampleRate * song.bpm / 60.0) : 0.0f;
        m.addItem (tr ("Project tempo"), atTempo > 0.0f, false, [set, atTempo] { set (atTempo); });
        const auto barBeats = (float) song.barTicks() / (float) ppq; // (round 190fg: a bar in quarter notes)
        for (const auto preset : clipops::timePresetBeats (song.meter()))
        {
            const auto bars = preset >= barBeats - 1.0e-4f ? preset / barBeats : 0.0f;
            const auto label = bars > 0.0f ? (bars == 1.0f ? tr ("1 bar") : tr ("{0} bars", { juce::String (bars, 0) }))
                                           : (preset == 1.0f ? tr ("1 beat") : tr ("{0} beats", { juce::String (preset, 0) }));
            m.addItem (label, true, now == preset, [set, preset] { set (preset); });
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&stretch));
    }

    // File row
    static constexpr int fileRowHeight = 34; // FL's File row (round 190df)
    juce::Label fileLabel, fileName;
    WheelIconButton loadButton { "load", Icon::open }, locateButton { "locate", Icon::browser }, removeButton { "remove", Icon::close };
    std::unique_ptr<juce::FileChooser> sampleChooser;
    // Content
    juce::ToggleButton keepOnDisk, resampleBox, loadRegionsBox, loadMarkersBox;
    juce::Label declickLabel;
    juce::ComboBox declick;
    // Playback
    MenuSlider startOffsetKnob, loopStartKnob, loopEndKnob;
    juce::Label startOffsetLabel, loopStartLabel, loopEndLabel;
    juce::ToggleButton useLoops, pingPong;
    std::pair<std::int64_t, std::int64_t> shownFileLoop { -1, -1 };
    std::int64_t shownFrames = 0;
    // Time stretching
    MenuSlider stretchPitchKnob, mulKnob, stretch;
    juce::Component stretchPitchRelease; // (round 190ud: apply()'s tag for the end of a drag of stretchPitchKnob; never shown)
    juce::Label stretchPitchLabel, mulLabel, stretchLabel, modeLabel;
    juce::ComboBox stretchMethod;
    // Precomputed effects (and FL's legacy panel)
    juce::ToggleButton removeDc, normalize, reverse, polarity, fadeStereo, swapStereo, clip;
    MenuSlider regionStart, lengthKnob, fadeIn, fadeOut, crossfade, trim;
    juce::Label regionStartLabel, lengthLabel, fadeInLabel, fadeOutLabel, crossfadeLabel, trimLabel;
    EffectsTargetSelect effectsTarget;
    MenuSlider boost, eq, ringMix, ringFreq, legacyCut, legacyRes, reverbAmount, stereoDelay, pogo;
    juce::Label boostLabel, eqLabel, ringMixLabel, ringFreqLabel, legacyCutLabel, legacyResLabel, reverbLabel, stereoDelayLabel, pogoLabel;
    juce::ComboBox reverbType;
    // the waveform
    ui::WaveformDisplay wave;
    struct SampleDragOut final : juce::MouseListener // (round 190ih: drag the sample out)
    {
        std::function<juce::String()> path;
        std::function<bool()> handleDragged; // (rollup 0.1.30: round 190im's Start / loop handles take the press)
        bool started = false;
        void mouseDown (const juce::MouseEvent&) override { started = false; }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (started || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 8 || path == nullptr || (handleDragged != nullptr && handleDragged()))
                return;
            const juce::File file (path());
            if (! file.existsAsFile())
                return;
            started = true;
            if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (e.eventComponent))
                container->startDragging (juce::String (BrowserComponent::dragDescription) + "|" + file.getFullPathName(), e.eventComponent);
            else
                juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, e.eventComponent);
        }
    };
    SampleDragOut waveDrag;
    juce::String wavePath;
    juce::ScrollBar waveScroll { false };
    // LYNX extras
    MenuSlider gain, attack, decay, sustain, release, cutoff, resonance;
    juce::Label gainLabel, attackLabel, decayLabel, sustainLabel, releaseLabel, cutoffLabel, resonanceLabel, extrasLabel;
    juce::ComboBox filterType;
    juce::ToggleButton cut, porta;
    juce::TextButton modulationButton;

    std::vector<std::pair<MenuSlider*, int>> tweakTargets; // knob -> samplerparam
    std::vector<juce::Slider*> automatedShown;             // knobs showing their automation's value now
    std::uint32_t shownGeneration = 0;
    bool dropHighlight = false;
    int previewKey = -1, previewFrames = 0; // round 190w: the display's preview note (-1 = none)
    bool previewSeen = false;
};

// Built-in synth page: 3 oscillators, envelope and filter.
class SynthPanel final : public juce::Component,
                         private juce::ChangeListener,
                         private juce::Timer
{
public:
    SynthPanel (AudioEngine& e, ChannelRef c)
        : engine (e),
          ref (std::move (c))
    {
        for (int o = 0; o < 3; ++o)
        {
            auto& row = rows[(std::size_t) o];
            row.title.setText (tr ("Osc {0}", { juce::String (o + 1) }), juce::dontSendNotification);
            row.wave.addItemList ({ tr ("Sine"), tr ("Triangle"), tr ("Saw"), tr ("Square"), tr ("Noise"), tr ("Harmonics") }, 1);
            row.wave.onChange = [this] { apply(); };
            knob (row.octave, -3.0, 3.0, 1.0, " oct");
            knob (row.semitones, -11.0, 11.0, 1.0, " st");
            knob (row.detune, -100.0, 100.0, 1.0, " ct");
            knob (row.pan, -1.0, 1.0, 0.01, "");
            knob (row.level, 0.0, 4.0, 0.01, "");
            row.level.setSkewFactorFromMidPoint (1.0); // above 1: gain (Harmor goes up to +12 dB)
            addAndMakeVisible (row.title);
            addAndMakeVisible (row.wave);
        }

        knob (attack, 0.0, 5.0, 0.001, " s");
        knob (decay, 0.0, 5.0, 0.001, " s");
        knob (sustain, 0.0, 1.0, 0.01, "");
        knob (release, 0.0, 5.0, 0.001, " s");
        knob (cutoff, 20.0, 20000.0, 1.0, " Hz");
        knob (resonance, 0.0, 1.0, 0.01, "");
        knob (fm, 0.0, 8.0, 0.01, "");
        fm.setSkewFactorFromMidPoint (1.0);
        fm.setTooltip (tr ("FM: osc 3 (which stops sounding) modulates the phase of osc 1 and 2; 0 = off"));
        knob (fmDecay, 0.0, 5.0, 0.001, " s");
        fmDecay.setSkewFactorFromMidPoint (0.5);
        fmDecay.setTooltip (tr ("Time for the FM index to decay (0 = constant); the brightness fades like an electric piano"));
        knob (keyTrack, -1.0, 2.0, 0.01, "");
        keyTrack.setTooltip (tr ("Cutoff follows the note: cutoff octaves per note octave, relative to C3 (130.8 Hz)"));
        knob (sweep, 0.0, 100.0, 0.01, "");
        sweep.setSkewFactorFromMidPoint (2.0);
        sweep.setTooltip (tr ("Kick pitch sweep: the note starts (1 + value) times higher and falls"));
        knob (sweepTime, 0.001, 2.0, 0.001, " s");
        sweepTime.setSkewFactorFromMidPoint (0.1);
        sweepTime.setTooltip (tr ("Sweep time constant"));
        for (auto* b : { &bandLow, &bandMid, &bandHigh })
        {
            knob (*b, 0.0, 2.0, 0.01, "");
            b->setTooltip (tr ("3-band tone after the filter (low < 178 Hz < mid < 1.18 kHz < high); 1 = unchanged"));
        }
        ring.setButtonText (tr ("Ring"));
        ring.setTooltip (tr ("With AM on: ring modulation, (osc 1 + 2) × (1 − level + osc 3), like Sytrus's RM"));
        ring.onClick = [this] { apply(); };
        addAndMakeVisible (ring);

        modulationButton.setButtonText (tr ("Modulation (envelopes and LFOs)..."));
        modulationButton.onClick = [this] { showModulationFor (*this, engine, ref.index); };
        addAndMakeVisible (modulationButton);

        for (auto* s : { &attack, &decay, &release })
            s->setSkewFactorFromMidPoint (0.5);
        cutoff.setSkewFactorFromMidPoint (1000.0);

        const char* names[] = { TR_NOOP ("Octave"), TR_NOOP ("Semitone"), TR_NOOP ("Fine"), TR_NOOP ("Pan"), TR_NOOP ("Level"), TR_NOOP ("Attack"), TR_NOOP ("Decay"), TR_NOOP ("Sustain"), TR_NOOP ("Release"), TR_NOOP ("Cutoff"), TR_NOOP ("Resonance"), TR_NOOP ("Porta time"), TR_NOOP ("FM"), TR_NOOP ("FM decay"),
                                TR_NOOP ("Keytrack"), TR_NOOP ("Sweep"), TR_NOOP ("Sweep time"), TR_NOOP ("Low"), TR_NOOP ("Mid"), TR_NOOP ("High") };

        for (int i = 0; i < (int) labels.size(); ++i)
        {
            labels[(std::size_t) i].setText (tr (names[i]), juce::dontSendNotification);
            labels[(std::size_t) i].setJustificationType (juce::Justification::centred);
            labels[(std::size_t) i].setFont (theme::font (theme::type::caption));
            addAndMakeVisible (labels[(std::size_t) i]);
        }

        presetBox.setTextWhenNothingSelected (tr ("Presets..."));
        fillPresetBox();
        presetBox.beforePopup = [this] { fillPresetBox(); }; // (round 190fs: the user's presets as they are on disk now)
        presetBox.onChange = [this] {
            const auto presets = synthPresets();
            const auto id = presetBox.getSelectedId();
            const auto index = id - 1;
            presetBox.setSelectedId (0, juce::dontSendNotification);

            if (juce::isPositiveAndBelow (index, (int) presets.size()) && current() != nullptr)
                ref.edit (engine, [s = presets[(std::size_t) index].second] (ChannelDef& channelDef) { channelDef.synth = s; });
            else if (id >= userPresetId && id - userPresetId < userFiles.size())
                loadUserPreset (userFiles[id - userPresetId]);
            else if (id == savePresetId)
                saveUserPreset();
            else if (id == deletePresetId && lastUserPreset.existsAsFile())
            {
                lastUserPreset.deleteFile();
                lastUserPreset = juce::File();
            }
            else if (id == showFolderId)
                genpresetui::reveal (genpresetui::folderFor (InstrumentKind::synth));
        };
        addAndMakeVisible (presetBox);

        flPresets.setButtonText (tr ("FL presets..."));
        flPresets.setTooltip (tr ("The 3x Osc channel presets that ship with FL Studio (Patches\\Channel presets\\3x Osc)"));
        flPresets.onClick = [this] { showFlPresets(); };
        addAndMakeVisible (flPresets);

        filterTypeBox.addItemList ({ tr ("Low-pass"), tr ("Band-pass"), tr ("High-pass"), tr ("Notch") }, 1);
        filterTypeBox.setTooltip (tr ("Filter type"));
        filterTypeBox.onChange = [this] { apply(); };
        addAndMakeVisible (filterTypeBox);

        am.setButtonText ("AM");
        am.setTooltip (tr ("Osc 3 modulates the amplitude of osc 1 and 2 (like 3x Osc's AM); its level is the depth"));
        am.onClick = [this] { apply(); };
        addAndMakeVisible (am);

        knob (porta, 0.0, 2.0, 0.005, " t");
        porta.setSkewFactorFromMidPoint (0.25);
        porta.setTooltip (tr ("Portamento time, in beats (applies to the Porta button and to notes marked porta)"));
        portaOn.setButtonText (tr ("Porta")); // (round 190xt, audit UX-channelSettings-B04)
        portaOn.setTooltip (tr ("Portamento: the new note glides from the previous one (notes marked porta invert this)"));
        portaOn.onClick = [this] { apply(); };
        addAndMakeVisible (portaOn);

        mono.setButtonText ("Mono");
        mono.setTooltip (tr ("Single voice: the new note takes over the one currently sounding (basses and leads)"));
        mono.onClick = [this] { apply(); };
        addAndMakeVisible (mono);

        // issue #152 (round 190he): every knob is one of the synth's parameters (core/SynthParams.h), as FL's plugin
        // parameters are: right-click = FL's parameter menu (Link to controller, automation clip, Init song value); a
        // move is a tweak; the knobs follow MIDI links (refresh) and play their automation (timer)
        if (ref.index >= 0) // (a Patcher node: no automation target)
        {
            for (int o = 0; o < 3; ++o)
            {
                auto& row = rows[(std::size_t) o];
                wire (row.octave, synthparam::oscParam (o, synthparam::octave));
                wire (row.semitones, synthparam::oscParam (o, synthparam::semitones));
                wire (row.detune, synthparam::oscParam (o, synthparam::detune));
                wire (row.pan, synthparam::oscParam (o, synthparam::pan));
                wire (row.level, synthparam::oscParam (o, synthparam::level));
            }
            for (auto [slider, k] : { std::pair { &attack, (int) synthparam::attack }, { &decay, (int) synthparam::decay },
                                      { &sustain, (int) synthparam::sustain }, { &release, (int) synthparam::release },
                                      { &cutoff, (int) synthparam::cutoff }, { &resonance, (int) synthparam::resonance },
                                      { &porta, (int) synthparam::porta }, { &fm, (int) synthparam::fm }, { &fmDecay, (int) synthparam::fmDecay },
                                      { &keyTrack, (int) synthparam::keyTrack }, { &sweep, (int) synthparam::sweep },
                                      { &sweepTime, (int) synthparam::sweepTime }, { &bandLow, (int) synthparam::bandLow },
                                      { &bandMid, (int) synthparam::bandMid }, { &bandHigh, (int) synthparam::bandHigh } })
                wire (*slider, k);
        }

        refresh();
        engine.addChangeListener (this);
        setSize (720, 510);
        if (ref.index >= 0)
            startTimerHz (30); // the knobs follow their automation while the song plays (cheap while nothing moves)
    }

    ~SynthPanel() override
    {
        stopTimer();
        engine.removeChangeListener (this);
    }

    int getChannel() const noexcept { return ref.index; }

    void paint (juce::Graphics& g) override // round 170j: the art's canvas behind the controls
    {
        const skin::StyleScope styleScope (skin::resolve (skin::Style::themed, skin::Art::lynxSynth), skin::Art::lynxSynth);
        skin::canvas (g, getLocalBounds().toFloat(), skin::artAccent (skin::Art::lynxSynth));
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (10);
        auto topRow = area.removeFromTop (24);
        presetBox.setBounds (topRow.removeFromLeft (200));
        mono.setBounds (topRow.removeFromLeft (90).withTrimmedLeft (16));
        am.setBounds (topRow.removeFromLeft (52));
        ring.setBounds (topRow.removeFromLeft (60));
        flPresets.setBounds (topRow.removeFromLeft (130).reduced (4, 0));
        portaOn.setBounds (topRow.removeFromLeft (70));
        filterTypeBox.setBounds (topRow.removeFromRight (140));
        area.removeFromTop (6);
        auto header = area.removeFromTop (16);
        header.removeFromLeft (150);

        for (int i = 0; i < oscKnobs; ++i)
            labels[(std::size_t) i].setBounds (header.removeFromLeft (88));

        for (auto& row : rows)
        {
            auto line = area.removeFromTop (64);
            row.title.setBounds (line.removeFromLeft (50).withSizeKeepingCentre (50, 24));
            row.wave.setBounds (line.removeFromLeft (100).withSizeKeepingCentre (96, 24));
            for (auto* s : { &row.octave, &row.semitones, &row.detune, &row.pan, &row.level })
                s->setBounds (line.removeFromLeft (88));
        }

        area.removeFromTop (10);
        auto names = area.removeFromTop (16);
        const auto w = area.getWidth() / 9;

        for (int i = oscKnobs; i < oscKnobs + 9; ++i)
            labels[(std::size_t) i].setBounds (names.removeFromLeft (w));

        auto knobsRow = area.removeFromTop (80);
        for (auto* s : { &attack, &decay, &sustain, &release, &cutoff, &resonance, &porta, &fm, &fmDecay })
            s->setBounds (knobsRow.removeFromLeft (w));

        area.removeFromTop (6);
        auto names2 = area.removeFromTop (16);
        for (int i = oscKnobs + 9; i < (int) labels.size(); ++i)
            labels[(std::size_t) i].setBounds (names2.removeFromLeft (w));
        auto knobsRow2 = area.removeFromTop (80);
        for (auto* s : { &keyTrack, &sweep, &sweepTime, &bandLow, &bandMid, &bandHigh })
            s->setBounds (knobsRow2.removeFromLeft (w));

        area.removeFromTop (12);
        modulationButton.setBounds (area.removeFromTop (26).withSizeKeepingCentre (260, 26));
    }

private:
    struct Row
    {
        juce::Label title;
        juce::ComboBox wave;
        MenuSlider octave, semitones, detune, pan, level;
    };

    static constexpr int oscKnobs = 5; // oscillator knob labels come first

    juce::TextButton modulationButton;
    juce::ToggleButton mono, am, portaOn;
    juce::TextButton flPresets;

    // menu with the presets from the FL install for the synths LYNX converts: the 3x Osc channel .fst
    // files (by letter) and, per generator, the "Plugin presets" folders (Sytrus, Harmor, GMS...)
    void showFlPresets()
    {
        const auto roots = findFlStudioRoots();
        const auto patches = juce::File (lynx::utf8text::toJuce (roots.data)).getChildFile ("Patches");
        auto sorted = [] (juce::Array<juce::File> files) {
            std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b) {
                return a.getFileName().compareNatural (b.getFileName()) < 0;
            });
            return files;
        };

        juce::PopupMenu menu;

        // 3x Osc: ~170 presets grouped by first letter
        {
            juce::PopupMenu threeOsc, sub;
            juce::juce_wchar letter = 0;
            for (const auto& f : sorted (patches.getChildFile ("Channel presets/3x Osc").findChildFiles (juce::File::findFiles, false, "*.fst")))
            {
                const auto first = juce::CharacterFunctions::toUpperCase (f.getFileName()[0]);
                if (first != letter && sub.getNumItems() > 0)
                {
                    threeOsc.addSubMenu (juce::String::charToString (letter), sub);
                    sub = {};
                }
                letter = first;
                sub.addItem (f.getFileNameWithoutExtension(), [this, f] { loadFlPreset (f); });
            }
            if (sub.getNumItems() > 0)
                threeOsc.addSubMenu (juce::String::charToString (letter), sub);
            if (threeOsc.getNumItems() > 0)
                menu.addSubMenu ("3x Osc", threeOsc);
        }

        // a preset folder as a menu: subfolders become submenus
        std::function<juce::PopupMenu (const juce::File&, int)> folderMenu = [&] (const juce::File& folder, int depth) {
            juce::PopupMenu m;
            if (depth < 3)
                for (const auto& dir : sorted (folder.findChildFiles (juce::File::findDirectories, false)))
                    if (auto sub = folderMenu (dir, depth + 1); sub.getNumItems() > 0)
                        m.addSubMenu (dir.getFileName(), sub);
            for (const auto& f : sorted (folder.findChildFiles (juce::File::findFiles, false, "*.fst;*.gmsynth")))
                m.addItem (f.getFileNameWithoutExtension(), [this, f] { loadFlPreset (f); });
            return m;
        };

        const auto generators = patches.getChildFile ("Plugin presets/Generators");
        for (const auto* name : { "Sytrus", "Harmor", "GMS", "Harmless", "MiniSynth", "Fruity DX10", "Fruit Kick", "Ogun", "Sakura", "Kepler", "Kepler Exo",
                                 "PoiZone", "Toxic Biohazard", "BassDrum" })
            if (auto sub = folderMenu (generators.getChildFile (name), 0); sub.getNumItems() > 0)
                menu.addSubMenu (name, sub);

        if (menu.getNumItems() == 0)
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("FL presets"),
                                                    tr ("FL presets not found (install FL Studio or check the Data\\Patches folder)."));
            return;
        }

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&flPresets));
    }

    void loadFlPreset (const juce::File& file)
    {
        juce::MemoryBlock data;

        if (! file.loadFileAsData (data) || current() == nullptr)
            return;

        const auto* bytes = static_cast<const std::uint8_t*> (data.getData());

        if (auto synth = synthFromFlPreset (std::vector<std::uint8_t> (bytes, bytes + data.getSize())))
            ref.edit (engine, [s = *synth] (ChannelDef& channelDef) { channelDef.synth = s; });
        else
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("FL presets"),
                                                    tr ("This preset is not for a synth LYNX SHARE converts, or it could not be read. Try another preset."));
    }
    MenuSlider porta;
    juce::ComboBox filterTypeBox;

    // a knob as the synth parameter k (issue #152)
    AutomationTarget targetOf (int k) const { return { AutomationTargetKind::channelParam, ref.index, 0, synthparam::target (k) }; }
    void wire (MenuSlider& slider, int k)
    {
        ui::setOwnMenu (slider);
        modring::tagSlider (slider, targetOf (k)); // (round 190ox)
        slider.onMenu = [this, &slider, k] { ui::showSliderMenu (slider, &engine, targetOf (k)); };
        slider.onDragStart = [this, k] { engine.noteTweaked (targetOf (k), true); engine.controlTweakedForUndo(); };
        slider.onDragEnd = [this, k] { engine.tweakReleased (targetOf (k)); };
        wired.push_back ({ &slider, k });
    }

    // the knobs an automation drives show its value while the song plays; when it stops they show the Song's again
    void timerCallback() override
    {
        if (isShowing())
            showAutomation (false);
    }

    // `force`: after refresh() put the Song's values back (the automated ones go on the automation's value again)
    void showAutomation (bool force)
    {
        if (wired.empty())
            return;
        const auto& shown = engine.getAutomationDisplay();
        if (! force && shown.getGeneration() == shownGeneration)
            return;
        shownGeneration = shown.getGeneration();
        if (automatedShown.empty() && ! shown.any())
            return;
        const auto* c = current();
        if (c == nullptr)
            return;
        const juce::ScopedValueSetter<bool> guard (updating, true);
        std::vector<juce::Slider*> now;
        for (const auto& [slider, k] : wired)
        {
            if (slider->isMouseButtonDown())
                continue;
            const auto v = shown.valueOf (targetOf (k));
            const auto was = std::find (automatedShown.begin(), automatedShown.end(), slider) != automatedShown.end();
            if (v)
            {
                slider->setValue (synthparam::toNatural (k, *v), juce::dontSendNotification);
                now.push_back (slider);
            }
            else if (was && ! force)
                slider->setValue (synthparam::natural (c->synth, k), juce::dontSendNotification);
        }
        automatedShown = std::move (now);
    }

    std::vector<std::pair<MenuSlider*, int>> wired; // knob -> synth parameter
    std::vector<juce::Slider*> automatedShown;
    std::uint32_t shownGeneration = 0;

    void knob (juce::Slider& s, double lo, double hi, double step, const char* suffix)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 16);
        // round 170j: the plugin kit's knobs in LYNX Synth's own art ("the LYNX lab"), or the forced plugin style
        s.getProperties().set (skin::sliderProperty, (juce::int64) skin::artAccent (skin::Art::lynxSynth).getARGB());
        s.getProperties().set (skin::styleProperty, skin::packStyle (skin::Style::themed, skin::Art::lynxSynth));
        s.setRange (lo, hi, step);
        s.setTextValueSuffix (suffix);
        s.onValueChange = [this] { apply(); };
        addAndMakeVisible (s);
    }

    const ChannelDef* current() const
    {
        return ref.get (engine);
    }

    void refresh()
    {
        const auto* c = current();

        if (c == nullptr)
            return;

        updating = true;
        const auto& s = c->synth;

        for (std::size_t o = 0; o < 3; ++o)
        {
            rows[o].wave.setSelectedId ((int) s.osc[o].wave + 1, juce::dontSendNotification);
            rows[o].octave.setValue (s.osc[o].octave, juce::dontSendNotification);
            rows[o].detune.setValue (s.osc[o].detune, juce::dontSendNotification);
            rows[o].semitones.setValue (s.osc[o].semitones, juce::dontSendNotification);
            rows[o].pan.setValue (s.osc[o].pan, juce::dontSendNotification);
            rows[o].level.setValue (s.osc[o].level, juce::dontSendNotification);
        }

        attack.setValue (s.attack, juce::dontSendNotification);
        decay.setValue (s.decay, juce::dontSendNotification);
        sustain.setValue (s.sustain, juce::dontSendNotification);
        release.setValue (s.release, juce::dontSendNotification);
        cutoff.setValue (s.cutoff, juce::dontSendNotification);
        resonance.setValue (s.resonance, juce::dontSendNotification);
        mono.setToggleState (s.mono, juce::dontSendNotification);
        am.setToggleState (s.am, juce::dontSendNotification);
        porta.setValue (s.portaBeats, juce::dontSendNotification);
        portaOn.setToggleState (s.porta, juce::dontSendNotification);
        filterTypeBox.setSelectedId (s.filterType + 1, juce::dontSendNotification);
        fm.setValue (s.fm, juce::dontSendNotification);
        fmDecay.setValue (s.fmDecay, juce::dontSendNotification);
        keyTrack.setValue (s.keyTrack, juce::dontSendNotification);
        sweep.setValue (s.sweep, juce::dontSendNotification);
        sweepTime.setValue (s.sweepTime, juce::dontSendNotification);
        bandLow.setValue (s.bandGain[0], juce::dontSendNotification);
        bandMid.setValue (s.bandGain[1], juce::dontSendNotification);
        bandHigh.setValue (s.bandGain[2], juce::dontSendNotification);
        ring.setToggleState (s.ring, juce::dontSendNotification);

        updating = false;
        showAutomation (true); // (issue #152: an automated knob keeps showing its automation)

        if (auto* w = findParentComponentOfClass<juce::DocumentWindow>())
            w->setName (tr ("LYNX Synth settings - {0}", { lynx::utf8text::toJuce (c->name) })); // (round 190ss, #307: the window names the instrument)
    }

    void apply()
    {
        if (updating || current() == nullptr)
            return;

        auto s = current()->synth; // keeps what this window does not show (envelopes and LFOs)

        for (std::size_t o = 0; o < 3; ++o)
            s.osc[o] = { (Waveform) juce::jlimit (0, 5, rows[o].wave.getSelectedId() - 1), (int) rows[o].octave.getValue(),
                         (float) rows[o].detune.getValue(), (float) rows[o].level.getValue(), (int) rows[o].semitones.getValue(),
                         (float) rows[o].pan.getValue() };

        s.attack = (float) attack.getValue();
        s.decay = (float) decay.getValue();
        s.sustain = (float) sustain.getValue();
        s.release = (float) release.getValue();
        s.cutoff = (float) cutoff.getValue();
        s.resonance = (float) resonance.getValue();
        s.mono = mono.getToggleState();
        s.am = am.getToggleState();
        s.portaBeats = (float) porta.getValue();
        s.porta = portaOn.getToggleState();
        s.filterType = juce::jlimit (0, 3, filterTypeBox.getSelectedId() - 1);
        s.fm = (float) fm.getValue();
        s.fmDecay = (float) fmDecay.getValue();
        if (s.fmDecay <= 0.0f)
            s.fmSustain = 1.0f;
        s.keyTrack = (float) keyTrack.getValue();
        s.sweep = (float) sweep.getValue();
        s.sweepTime = (float) sweepTime.getValue();
        s.bandGain = { (float) bandLow.getValue(), (float) bandMid.getValue(), (float) bandHigh.getValue() };
        s.ring = ring.getToggleState();

        if (s == current()->synth)
            return;

        ref.edit (engine, [s] (ChannelDef& channelDef) { channelDef.synth = s; });
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        if (current() == nullptr)
        {
            if (auto* w = findParentComponentOfClass<juce::DocumentWindow>())
                juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<juce::DocumentWindow> (w)] {
                    if (safe != nullptr)
                        safe->closeButtonPressed();
                });
            return;
        }

        refresh();
    }

    AudioEngine& engine;
    ChannelRef ref;
    bool updating = false;
    std::array<Row, 3> rows;
    MenuSlider attack, decay, sustain, release, cutoff, resonance, fm, fmDecay, keyTrack, sweep, sweepTime, bandLow, bandMid, bandHigh;
    juce::ToggleButton ring;
    std::array<juce::Label, 20> labels;
    // round 190fs: the box lists LYNX's synth presets, then the user's own ("Your presets") and the preset items of
    // LYNX's other preset menus (Save preset..., Delete preset, Show the presets folder)
    struct PresetBox final : public juce::ComboBox
    {
        std::function<void()> beforePopup;
        void showPopup() override
        {
            if (beforePopup)
                beforePopup();
            juce::ComboBox::showPopup();
        }
    };
    static constexpr int userPresetId = 1001, savePresetId = 3001, deletePresetId = 3002, showFolderId = 3003;
    PresetBox presetBox;
    juce::Array<juce::File> userFiles;
    juce::File lastUserPreset; // the user's preset loaded or saved last (Delete preset)

    void fillPresetBox()
    {
        presetBox.clear (juce::dontSendNotification);
        const auto presets = synthPresets();
        for (int i = 0; i < (int) presets.size(); ++i)
            presetBox.addItem (lynx::utf8text::toJuce (presets[(std::size_t) i].first), i + 1);
        userFiles = genpresetui::userPresets (InstrumentKind::synth);
        if (! userFiles.isEmpty())
        {
            presetBox.addSectionHeading (tr ("Your presets"));
            for (int i = 0; i < userFiles.size(); ++i)
                presetBox.addItem (userFiles[i].getFileNameWithoutExtension(), userPresetId + i);
        }
        presetBox.addSeparator();
        presetBox.addItem (tr ("Save preset..."), savePresetId);
        if (lastUserPreset.existsAsFile())
            presetBox.addItem (tr ("Delete preset \"{0}\"", { lastUserPreset.getFileNameWithoutExtension() }), deletePresetId);
        presetBox.addItem (tr ("Show the presets folder"), showFolderId);
    }

    void loadUserPreset (const juce::File& file)
    {
        const auto preset = genpresetui::read (file);
        const auto* d = current();
        if (! preset || d == nullptr)
            return;
        if (auto changed = genpresets::withPreset (*d, *preset))
        {
            ref.edit (engine, [c = std::move (*changed)] (ChannelDef& channelDef) {
                if (channelDef.instrument == c.instrument)
                    channelDef = c;
            });
            lastUserPreset = file;
        }
        else
            ui::postHint ({ tr ("This preset is for {0}.", { lynx::utf8text::toJuce (genpresets::engineName (preset->kind)) }), {} }, 2500);
    }

    void saveUserPreset()
    {
        const auto* d = current();
        if (d == nullptr)
            return;
        genpresetui::askName (*this, lynx::utf8text::toJuce (d->name), [safe = juce::Component::SafePointer<SynthPanel> (this)] (const juce::String& name) {
            if (safe != nullptr)
                safe->saveNamed (name);
        });
    }

public:
    bool saveNamed (const juce::String& name)
    {
        const auto* now = current();
        if (now == nullptr)
            return false;
        juce::File written;
        juce::String error;
        if (! genpresetui::save (*now, name, written, error))
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Save preset"), error);
            return false;
        }
        lastUserPreset = written;
        return true;
    }

    // the box's list as it opens (shots)
    juce::PopupMenu presetBoxMenu()
    {
        fillPresetBox();
        return *presetBox.getRootMenu();
    }

private:
};

// --- FL's channel window frame (REA round 143b) --------------------------------------------------------------
// FL 2026 draws every channel's settings window the same way: a header strip with the channel's tabs on the left
// (the instrument / plugin page, the wrench "Miscellaneous functions" page) and ON, PAN, VOL and TRACK on the right
// [EXEC: FL 2026 build 5654, "Detailed settings" of a generator and of a sampler]. LYNX does the same around its own
// instrument pages, in its own style; the envelopes and LFOs of the synth and the sampler are the "Envelope /
// instrument" tab instead of a second window.

// A small rotary control with LYNX's control contract (drag, Ctrl = fine, wheel, Alt / middle-click / double-click
// reset, right-click menu with automation items when the spec has a target); the hint bar shows its name and value.
class FrameKnob final : public juce::Component,
                        public ui::HintSource,
                        private juce::Timer
{
public:
    FrameKnob (AudioEngine& e, std::function<ui::ValueSpec()> makeSpec, std::function<double()> get, std::function<void (double)> set,
               juce::String caption)
        : engine (e), specOf (std::move (makeSpec)), getter (std::move (get)), setter (std::move (set)), label (std::move (caption))
    {
        setRepaintsOnMouseActivity (true);
        if (specOf().target)
            startTimerHz (30); // follows its automation while the song plays (issue #12)
    }

    // the value drawn: the automation's while the song plays (pan / volume: the targets these knobs have), else the Song's
    double shownValue (const ui::ValueSpec& spec) const
    {
        if (spec.target && ! isMouseButtonDown())
            if (const auto v = engine.getAutomationDisplay().valueOf (*spec.target))
                return spec.target->kind == AutomationTargetKind::channelPan || spec.target->kind == AutomationTargetKind::mixerPan
                           ? (double) *v * 2.0 - 1.0
                       // the Levels adjustment (round 190dz): automation's 0..1 over the knob's own range
                       : spec.target->kind == AutomationTargetKind::channelAdjust ? spec.minimum + (double) *v * (spec.maximum - spec.minimum)
                       // the PITCH knob (round 190ti): automation's 0..1 over FL's ±48 semitones, the knob in semitones
                       : spec.target->kind == AutomationTargetKind::channelParam && spec.target->param == channelPitchParam ? pitchShown (*spec.target, *v)
                                                                                  : (double) *v;
        return getter();
    }

    double pitchShown (const AutomationTarget& t, float v) const
    {
        const auto& song = engine.getSong();
        if (t.index < 0 || t.index >= (int) song.channels.size())
            return getter();
        const auto& c = song.channels[(std::size_t) t.index];
        return (double) (channelPitchShift (c) + channelPitchSemitones (c, v));
    }

    void timerCallback() override
    {
        if (! isShowing())
            return;
        if (const auto generation = engine.getAutomationDisplay().getGeneration(); generation != shownGeneration)
        {
            shownGeneration = generation;
            repaint();
        }
    }
    std::uint32_t shownGeneration = 0;

    ui::Hint hintAt (juce::Point<int>) override
    {
        return ui::valueHint (specOf(), getter(), doubleClicked ? tr ("[LMB] drag or [Wheel] changes  [2xLMB] show in the Mixer  [RMB] menu")
                                                                : ui::valueGestures());
    }

    // FL's number wheel (round 168s, issue #32): the value in a box over the caption instead of a knob; the whole
    // control is the hit area, a notch / 7.5 px of drag = one step (ui::digitWheel). Double-click: `doubleClicked`.
    bool digitBox = false;
    // issue #466 (round 190wm): the box's own text when it differs from the hint's value (TRACK: the number only, as in FL;
    // the hint bar keeps "N · insert name"). Empty: the spec's text
    std::function<juce::String (double)> boxText;
    juce::String digitText (const ui::ValueSpec& spec) const { return boxText ? boxText (getter()) : spec.text (getter()); }
    juce::String boxTextForCheck() const { return digitBox ? digitText (specOf()) : juce::String(); } // (issue #466, checks)
    juce::String hintValueForCheck() const { return specOf().text (getter()); }
    std::function<void()> doubleClicked;
    std::function<void (juce::PopupMenu&)> extraMenuItems;
    // Round 190in (design190ia FW-3 / FW-4): FL's header look — a 30 px knob with no value line (the value shows in the
    // hint bar and the drag tip), a bold caption under it; a number wheel as FL's red digit badge (`joinLeft`: RANGE,
    // attached to the PITCH knob at its left). `restArc`: the arc's colour at rest (VOL: FL's green ring).
    bool headerLook = false, joinLeft = false;
    juce::Colour restArc;
    std::function<juce::Colour()> restArcNow; // (issue #574: asked at each paint, for a ring that follows the theme or the effect)
    static constexpr float headerKnob = 30.0f, headerCaptionTop = 34.0f;
    // Round 191aa: FL 2026's Misc page controls (FL captures misc035_191aa/gui/raw f06, f13). `sideCaption`: a number box
    // (`digitBox`) with its caption on its left in the body face, as FL's "Max", "Cut", "By", "Range", "Repeat", "Echoes";
    // the box `boxWidth` px wide at the right. `sliderLook`: FL's horizontal slider (Root note › Fine tune, Tracking › Mid):
    // the caption on the left (`captionWidth` px), a track with a thumb, a horizontal drag moves it (Ctrl = fine);
    // `sliderFromCentre`: its fill starts at the middle (bipolar), else at the left. `dimWhenDisabled`: greyed as FL's
    // disabled controls (the page's knobs; other pages keep their look).
    bool sideCaption = false, sliderLook = false, sliderFromCentre = false, dimWhenDisabled = false;
    int boxWidth = 40, captionWidth = 0;
    juce::String controlKind() const { return sliderLook ? "slider" : digitBox ? "box" : "knob"; } // (round 191aa checks)
    juce::String captionText() const { return label; }

    void enablementChanged() override
    {
        if (dimWhenDisabled)
            setAlpha (isEnabled() ? 1.0f : theme::colour::disabledAlpha);
        repaint();
    }

    // the side caption's column: `captionWidth`, else the caption's own width in the body face (and a gap)
    int sideCaptionWidth() const
    {
        return captionWidth > 0 ? captionWidth : (int) std::ceil (textcache::stringWidth (theme::font (theme::type::body), label)) + 6;
    }

    juce::Rectangle<float> sliderTrack() const
    {
        auto b = getLocalBounds().toFloat();
        b.removeFromLeft ((float) sideCaptionWidth());
        return b.reduced (8.0f, 0.0f);
    }

    void paintSideCaption (juce::Graphics& g, juce::Rectangle<float> area) const
    {
        const auto base = theme::font (theme::type::body);
        g.setColour (theme::colour::textPrimary);
        // (a translation longer than its column takes a smaller size, down to 7 px, before a "…": the text-fit gate)
        g.setFont (fittedFont (base, label, area.getWidth() - 2.0f));
        lynx::textcache::drawFittedText (g, label, area.toNearestInt(), sliderLook ? juce::Justification::centredLeft : juce::Justification::centredRight, 1, 1.0f);
    }

    void paintSlider (juce::Graphics& g, const ui::ValueSpec& spec)
    {
        using namespace theme;
        auto b = getLocalBounds().toFloat();
        paintSideCaption (g, b.removeFromLeft ((float) sideCaptionWidth()));
        const auto track = sliderTrack();
        const auto hot = isMouseOverOrDragging() || drag.isActive();
        const auto shown = shownValue (spec);
        const auto v = (float) juce::jlimit (0.0, 1.0, (shown - spec.minimum) / juce::jmax (1e-9, spec.maximum - spec.minimum));
        const auto y = track.getCentreY() - 2.0f;
        const auto groove = juce::Rectangle<float> (track.getX(), y - 2.0f, track.getWidth(), 4.0f);
        g.setColour (colour::bg0);
        g.fillRoundedRectangle (groove, 2.0f);
        const auto x = track.getX() + v * track.getWidth();
        const auto from = sliderFromCentre ? track.getCentreX() : track.getX();
        g.setColour (hot ? colour::accent : colour::knobArc);
        g.fillRect (juce::Rectangle<float> (juce::jmin (from, x), y - 1.0f, std::abs (x - from), 2.0f));
        // the scale under the groove (FL's ticks), the middle one longer on a slider from the centre
        g.setColour (colour::border);
        for (int i = 0; i <= 10; ++i)
        {
            const auto tx = std::round (track.getX() + track.getWidth() * (float) i / 10.0f);
            const auto longer = sliderFromCentre && i == 5;
            g.fillRect (juce::Rectangle<float> (tx, y + 5.0f, 1.0f, longer ? 5.0f : 3.0f));
        }
        // the thumb: a small round knob with its line, as the page's knobs
        const auto thumb = juce::Rectangle<float> (15.0f, 15.0f).withCentre ({ x, y });
        g.setColour (colour::bg5);
        g.fillEllipse (thumb);
        g.setColour (hot ? colour::accent : colour::textSecondary);
        g.drawEllipse (thumb.reduced (0.5f), 1.0f);
        g.setColour (hot ? colour::accent : colour::textPrimary);
        g.fillRect (juce::Rectangle<float> (x - 0.75f, thumb.getY() + 2.0f, 1.5f, thumb.getHeight() - 4.0f));
    }

    juce::Rectangle<float> badgeArea() const
    {
        const auto b = getLocalBounds().toFloat();
        // (round 190wt, audit W3 C-channelSettings: TRACK's badge takes its column's width, so three digits fit: "1..." was
        // insert 125)
        const auto w = joinLeft ? 28.0f : juce::jmax (40.0f, b.getWidth());
        return { joinLeft ? 0.0f : b.getCentreX() - w * 0.5f, 5.0f, w, 26.0f };
    }

    void paintHeaderLook (juce::Graphics& g, const ui::ValueSpec& spec)
    {
        using namespace theme;
        const auto b = getLocalBounds().toFloat();
        const auto hot = isMouseOverOrDragging() || drag.isActive();
        auto caption = juce::Rectangle<float> (b.getX(), headerCaptionTop, b.getWidth(), 10.0f);
        if (digitBox)
        {
            const auto badge = badgeArea();
            juce::Path p;
            p.addRoundedRectangle (badge.getX(), badge.getY(), badge.getWidth(), badge.getHeight(), 4.0f, 4.0f, ! joinLeft, true, ! joinLeft, true);
            // (issue #454, round 190wm, audit 190wd C3: the hover fill and the edge were fixed reds next to the accent; now
            // mixes of the accent tokens, the same shades with the red accent)
            g.setColour (hot ? colour::accentMuted.interpolatedWith (colour::accent, 0.12f) : colour::accentMuted);
            g.fillPath (p);
            g.setColour (drag.isActive() ? colour::accent : colour::accentMuted.interpolatedWith (colour::accent, 0.33f));
            g.strokePath (p, juce::PathStrokeType (1.0f));
            // FL's ‹ › marks at the badge's right edge (the wheel)
            g.setColour (colour::textSecondary.withAlpha (0.8f));
            const auto mx = badge.getRight() - 5.0f, my = badge.getCentreY();
            for (const auto dy : { -4.0f, 4.0f })
            {
                juce::Path m;
                m.startNewSubPath (mx - 1.5f, my + dy - 2.0f);
                m.lineTo (mx + 1.0f, my + dy);
                m.lineTo (mx - 1.5f, my + dy + 2.0f);
                g.strokePath (m, juce::PathStrokeType (1.0f));
            }
            g.setColour (colour::textPrimary);
            g.setFont (font (theme::px (18.0f), true));
            lynx::textcache::drawFittedText (g, digitText (spec), badge.withTrimmedRight (9.0f).reduced (2.0f, 0.0f).toNearestInt(), juce::Justification::centredRight, 1, 1.0f);
            if (joinLeft) // (round 190wt: RANGE's caption spans its whole column, past the badge, as FL's runs past it: "RA..." was cut)
                caption = caption.withX (badge.getX()).withWidth (b.getWidth());
        }
        else
        {
            const auto shown = shownValue (spec);
            const auto v = (float) juce::jlimit (0.0, 1.0, (shown - spec.minimum) / juce::jmax (1e-9, spec.maximum - spec.minimum));
            const auto knob = juce::Rectangle<float> (headerKnob, headerKnob).withCentre ({ b.getCentreX(), 3.0f + headerKnob * 0.5f });
            drawKnob (g, knob, v, spec.minimum < 0.0, hot ? colour::accent : restArcNow ? restArcNow() : restArc.isTransparent() ? colour::knobArc : restArc, isMouseOver());
        }
        // (FL's RANGE caption is the dim one of the strip)
        g.setColour (hot ? colour::textPrimary : joinLeft ? colour::textDisabled : colour::textSecondary);
        // round 190zg: a translated caption longer than its column takes a smaller size, down to 7 px (de "TONHÖHE",
        // ru "ДИАПАЗОН", pl "PANORAMA" were "TON…", "ДИАП…", "PAN…"); English draws as before
        const auto text = caps (label);
        g.setFont (fittedFont (font (type::caption, true), text, (float) caption.toNearestInt().getWidth() - 4.0f)); // (2 px a side: >= 4 px between)
        lynx::textcache::drawFittedText (g, text, caption.toNearestInt(), juce::Justification::centred, 1, 1.0f);
    }

    void paint (juce::Graphics& g) override
    {
        const auto spec = specOf();
        if (headerLook)
        {
            paintHeaderLook (g, spec);
            return;
        }
        if (sliderLook)
        {
            paintSlider (g, spec);
            return;
        }
        if (digitBox && sideCaption)
        {
            // FL's number box with its caption at its left (round 191aa)
            auto area = getLocalBounds().toFloat();
            const auto box = area.removeFromRight ((float) boxWidth).withSizeKeepingCentre ((float) boxWidth, juce::jmin (22.0f, area.getHeight()));
            g.setColour (theme::drawDigitDisplay (g, box, isMouseOverOrDragging() || drag.isActive(), false, true));
            g.setFont (theme::font (theme::px (13.0f), true));
            g.drawFittedText (digitText (spec), box.withTrimmedRight (theme::digitMarksWidth).reduced (3.0f, 0.0f).toNearestInt(),
                              juce::Justification::centredRight, 1, 1.0f);
            paintSideCaption (g, area.withTrimmedRight (5.0f));
            return;
        }
        auto area = getLocalBounds().toFloat();
        const auto caption = area.removeFromBottom (twoLineRoom() ? 19.0f : 13.0f); // (round 190oo WG-31)
        if (digitBox)
        {
            // FL's digiwheel (c_f14): a display about 22 px high, the value right-aligned before up / down marks; here dark,
            // red only while touched
            const auto box = area.withSizeKeepingCentre (juce::jmin (area.getWidth() - 2.0f, 48.0f), juce::jmin (22.0f, area.getHeight() - 4.0f));
            g.setColour (theme::drawDigitDisplay (g, box, isMouseOverOrDragging() || drag.isActive(), false, true));
            g.setFont (theme::font (theme::px (13.0f), true));
            g.drawFittedText (digitText (spec), box.withTrimmedRight (theme::digitMarksWidth).reduced (3.0f, 0.0f).toNearestInt(),
                              juce::Justification::centredRight, 1, 1.0f);
            g.setColour (theme::colour::textSecondary);
            drawCaption (g, caption);
            return;
        }
        const auto valueArea = compactLook ? juce::Rectangle<float>() : area.removeFromBottom (13.0f);
        const auto size = juce::jmin (area.getWidth(), area.getHeight(), compactLook ? compactDial : 1000.0f);
        const auto shown = shownValue (spec);
        const auto v = (float) juce::jlimit (0.0, 1.0, (shown - spec.minimum) / juce::jmax (1e-9, spec.maximum - spec.minimum));
        theme::drawKnob (g, juce::Rectangle<float> (size, size).withCentre (compactLook ? area.getCentre().translated (0.0f, 5.0f) : area.getCentre()), v, spec.minimum < 0.0,
                         isMouseOverOrDragging() ? theme::colour::accent : theme::colour::knobArc, isMouseOver());
        if (! compactLook)
        {
            g.setFont (theme::font (theme::type::caption));
            g.setColour (theme::colour::textPrimary);
            // squeezed (down to 65 %) before an ellipsis: translated captions are often longer (round 165o)
            auto valueText = spec.text (shown);
            // (round 190oj WG-5: a value read in several units — Levels adjustment's "100% 0.0dB 1.00" — shows its first one
            // under the knob when the whole does not fit, as FL does; the hint bar keeps the whole)
            if (valueText.containsChar (' ') && textcache::stringWidth (g.getCurrentFont(), valueText) > valueArea.getWidth())
                valueText = valueText.upToFirstOccurrenceOf (" ", false, false);
            lynx::textcache::drawFittedText (g, valueText, valueArea.toNearestInt(), juce::Justification::centred, 1, 1.0f);
        }
        g.setColour (theme::colour::textSecondary);
        drawCaption (g, caption);
    }

    // Round 190oo (design review 2, WG-31): the caption under the knob keeps 2 px from each side, so neighbouring
    // captions stay >= 4 px apart (ru "ГРУППА ОБРЕЗ..." ran into "ОБРЕЗАЕТСЯ", de "WIEDERHOLEN" was squeezed to ~0.6);
    // one longer than its box takes the 9 px caption face, on two lines when its page gave the knob the room
    // (twoLineCaption, MiscPanel), else on one. An English caption that fits draws as before. (Issue #379, round 190ul:
    // no longer squeezed to 80 % first; a smaller face, never narrower glyphs.)
    bool twoLineCaption = false;
    bool compactLook = false; // no value line under the knob: the caption sits right under the dial (value: hint bar / drag tip)
    static constexpr float compactDial = 34.0f; // the dial's size in the compact look (smaller than its slot: space between knobs)

    // two-line captions need the taller knob rows of their page (round 190oo WG-31); a compact knob row is shorter
    bool twoLineRoom() const noexcept { return twoLineCaption && (compactLook || getHeight() >= 70); }

    // round 190zg (sub-round b's K-a11yScreenReader d5a8e4 hook): a screen reader reads the channel window's knobs as
    // sliders: the name the hint shows, the value as the hint shows it, the range; set as a drag does, the menu opens
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        a11y::Spec s;
        s.role = juce::AccessibilityRole::slider;
        s.title = [this] { return specOf().name; };
        s.value = a11y::Value::of (specOf(), getter, [this] (double v) { setter (v); repaint(); });
        s.showMenu = [this] { ui::showValueMenu (*this, &engine, specOf(), getter(), setter); };
        return std::make_unique<a11y::Handler> (*this, s);
    }

    // round 190zg: `base`, or a smaller size of it (in quarter px, down to `floorPx`) that fits `text` into `room` px on
    // one line: the last step before a "…"
    static juce::Font fittedFont (const juce::Font& base, const juce::String& text, float room, float floorPx = 7.0f)
    {
        const auto width = textcache::stringWidth (base, text);
        if (width <= room || width <= 0.0f || base.getHeight() <= floorPx)
            return base;
        auto h = juce::jmax (floorPx, std::floor (base.getHeight() * room / width * 4.0f) / 4.0f);
        for (int i = 0; i < 8 && h > floorPx && textcache::stringWidth (base.withHeight (h), text) > room; ++i)
            h = juce::jmax (floorPx, h - 0.25f);
        return base.withHeight (h);
    }

    bool captionNeedsTwoLines (float width) const
    {
        const auto text = theme::caps (label);
        return textfit::captionFit (textcache::stringWidth (theme::font (theme::type::caption, true), text), width - 4.0f, text.containsChar (' '), true)
               == textfit::CaptionFit::twoLines;
    }

    void drawCaption (juce::Graphics& g, juce::Rectangle<float> caption) const
    {
        const auto text = theme::caps (label);
        const auto box = caption.reduced (2.0f, 0.0f).translated (0.0f, compactLook ? 1.0f : 0.0f).toNearestInt();
        const auto normal = theme::font (theme::type::caption, compactLook);
        const auto fit = textfit::captionFit (textcache::stringWidth (normal, text), (float) box.getWidth(), text.containsChar (' '),
                                              twoLineRoom());
        const auto smallFace = theme::font (theme::px (9.0f), compactLook);
        // every one-line caption shares one centre line, whatever its face
        const bool wraps = fit == textfit::CaptionFit::twoLines && textcache::stringWidth (smallFace, text) > (float) box.getWidth();
        // round 190zg: longer than the 9 px face's line (one line: the text; two lines: its longest word), a smaller size
        // still, down to 7 px, before a "…" (de "WIEDERHOLEN", ru "ПОДСТРОЙКА", it "RIPETIZIONI" were cut)
        auto longest = text;
        if (wraps)
        {
            longest = {};
            for (const auto& word : juce::StringArray::fromTokens (text, " ", {}))
                if (textcache::stringWidth (smallFace, word) > textcache::stringWidth (smallFace, longest))
                    longest = word;
        }
        const auto face = fit == textfit::CaptionFit::normal ? normal : smallFace;
        const auto fitted = fit == textfit::CaptionFit::normal ? normal : fittedFont (smallFace, longest, (float) box.getWidth());
        g.setFont (fitted.getHeight() < face.getHeight() ? fitted : face);
        const auto drawBox = compactLook && ! wraps ? box.withHeight (juce::jmin (box.getHeight(), 13)) : box;
        g.drawFittedText (text, drawBox, compactLook && wraps ? juce::Justification::centredTop : juce::Justification::centred,
                        wraps ? 2 : 1, 1.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            if (! extraMenuItems)
            {
                ui::showValueMenu (*this, &engine, specOf(), getter(), setter);
                return;
            }
            const auto spec = specOf();
            juce::PopupMenu menu;
            menu.addSectionHeader (spec.name + ": " + spec.text (getter()));
            ui::addValueItems (menu, *this, &engine, spec, getter(), setter);
            menu.addSeparator();
            extraMenuItems (menu);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
            return;
        }
        if (ui::isResetClick (e))
        {
            setter (specOf().defaultValue);
            repaint();
            return;
        }
        drag.begin (sliderLook ? across (e) : e, getter());
    }

    // a slider's horizontal drag as the vertical one ValueDrag reads: right = up (round 191aa)
    static juce::MouseEvent across (const juce::MouseEvent& e) { return e.withNewPosition (juce::Point<float> (e.position.x, -e.position.x)); }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! drag.isActive())
            return;
        auto spec = specOf();
        if (sliderLook)
            spec.pixelsForRange = juce::jmax (20.0, (double) sliderTrack().getWidth()); // the whole range across the track
        setter (drag.update (sliderLook ? across (e) : e, spec));
        ui::showValueTip (*this, getLocalBounds(), spec.text (getter()));
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        drag.end();
        ui::hideValueTip();
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (doubleClicked)
        {
            doubleClicked();
            return;
        }
        setter (specOf().defaultValue);
        repaint();
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (const auto v = ui::wheelValue (getter(), e, wheel, specOf()))
        {
            setter (*v);
            ui::flashValueTip (*this, getLocalBounds(), specOf().text (getter()));
            repaint();
        }
    }

private:
    AudioEngine& engine;
    std::function<ui::ValueSpec()> specOf;
    std::function<double()> getter;
    std::function<void (double)> setter;
    juce::String label;
    ui::ValueDrag drag;
};

juce::String channelNameOf (const Song& song, int channel)
{
    if (channel < 0 || channel >= (int) song.channels.size())
        return "?";
    const auto& n = song.channels[(std::size_t) channel].name;
    return n.empty() ? tr ("Channel {0}", { juce::String (channel + 1) }) : lynx::utf8text::toJuce (n);
}

// An integer spec shown as a number, 0 as "--" (FL's empty number boxes).
ui::ValueSpec countSpec (const juce::String& name, int maximum, int defaultValue, std::function<juce::String (int)> text = {})
{
    ui::ValueSpec spec;
    spec.name = name;
    spec.maximum = maximum;
    spec.defaultValue = defaultValue;
    spec.interval = 1.0;
    spec.pixelsForRange = juce::jlimit (60.0, 400.0, 5.0 * maximum);
    spec.toText = [text] (double v) {
        const auto i = juce::roundToInt (v);
        if (text)
            return text (i);
        return i == 0 ? juce::String ("--") : juce::String (i);
    };
    spec.fromText = [] (const juce::String& t) -> std::optional<double> {
        const auto digits = t.retainCharacters ("0123456789");
        return digits.isEmpty() ? std::optional<double> (0.0) : std::optional<double> (digits.getDoubleValue());
    };
    return spec;
}

// Round 191k-7 (B-LiveMidiVelocity): the transfer graph of the channel's Velocity slot (Live's Velocity device: input
// velocity across, output up, a 4 x 4 grid; the curve over Lowest … Lowest + Range, the Random band around it)
class VelocityFxGraph final : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<VelocityFx()> fx;

    void paint (juce::Graphics& g) override
    {
        using namespace theme;
        const auto r = getLocalBounds().toFloat();
        g.setColour (colour::bg0);
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (colour::border);
        for (int i = 1; i < 4; ++i)
        {
            g.drawVerticalLine ((int) (r.getX() + r.getWidth() * (float) i / 4.0f), r.getY(), r.getBottom());
            g.drawHorizontalLine ((int) (r.getY() + r.getHeight() * (float) i / 4.0f), r.getX(), r.getRight());
        }
        if (! fx)
            return;
        const auto v = fx();
        const auto on = v.enabled;
        auto at = [&r] (double in, double out) {
            return juce::Point<float> (r.getX() + (float) ((in - 1.0) / 126.0) * r.getWidth(), r.getBottom() - (float) ((out - 1.0) / 126.0) * r.getHeight());
        };
        juce::Path line, band;
        std::vector<juce::Point<float>> upper, lower;
        bool started = false;
        for (int x = 1; x <= 127; ++x)
        {
            float vel = (float) x / 127.0f;
            std::uint32_t none = 0;
            auto plain = v;
            plain.random = 0.0f;
            if (! velfx::map (plain, vel, none))
            {
                started = false; // (Gate: no note out there)
                continue;
            }
            const auto out = (double) vel * 127.0;
            const auto p = at ((double) x, out);
            if (! started)
                line.startNewSubPath (p);
            else
                line.lineTo (p);
            started = true;
            upper.push_back (at ((double) x, juce::jmin (127.0, out + v.random)));
            lower.push_back (at ((double) x, juce::jmax (1.0, out - v.random)));
        }
        if (v.random > 0.0f && ! upper.empty())
        {
            band.startNewSubPath (upper.front());
            for (const auto& p : upper)
                band.lineTo (p);
            for (auto it = lower.rbegin(); it != lower.rend(); ++it)
                band.lineTo (*it);
            band.closeSubPath();
            g.setColour (colour::textSecondary.withAlpha (on ? 0.22f : 0.1f));
            g.fillPath (band);
        }
        g.setColour (on ? colour::accent : colour::textDisabled);
        g.strokePath (line, juce::PathStrokeType (1.5f));
    }
};

// The wrench tab: FL's "Miscellaneous functions" with what LYNX's channels have (Levels, Polyphony, Time, Group,
// Arpeggiator).
// FL's Root note keyboard (Misc tab, REA round 149): every key 0…127 (C0…G10, C5 = 60), the channel's root marked;
// a click sets it. LYNX's own drawing.
class RootKeyboard final : public juce::Component,
                           public juce::SettableTooltipClient,
                           private juce::ScrollBar::Listener
{
public:
    std::function<void (int)> onPick;
    // FL's key region ruler (round 164): a drag on the strip above the keys sets the notes the channel plays,
    // a double-click there gives it the whole keyboard back
    std::function<void (int, int)> onRegion;

    RootKeyboard()
    {
        bar.setAutoHide (false);
        bar.addListener (this);
        addAndMakeVisible (bar);
    }
    ~RootKeyboard() override { bar.removeListener (this); }

    void setRoot (int key)
    {
        root = key;
        // the keys are zoomed in (as FL's): bring the root into view when it is off screen, never while it is visible
        if (getWidth() > 0 && (keyLeft (key) < scrollX || keyRight (key) > scrollX + (float) getWidth()))
            centreOn (key);
        repaint();
    }
    void setRegion (int low, int high)
    {
        if (low != regionLow || high != regionHigh)
        {
            regionLow = low;
            regionHigh = high;
            repaint();
        }
    }

    void resized() override
    {
        bar.setBounds (0, getHeight() - barHeight, getWidth(), barHeight);
        if (needsCentre && getWidth() > 0)
        {
            needsCentre = false;
            centreOn (root);
        }
        else
            setScroll (scrollX);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace theme;
        const auto w = keyW;
        const auto top = (float) rulerHeight();
        const auto keysTop = (float) keysTopY();
        const auto keysH = keysBottom() - keysTop;
        g.reduceClipRegion (0, 0, getWidth(), getHeight() - barHeight);
        g.addTransform (juce::AffineTransform::translation (-scrollX, 0.0f)); // everything below is in "all 128 keys" coordinates
        if (onRegion)
        {
            const auto ruler = juce::Rectangle<float> (0.0f, 0.0f, totalWidth(), top - 2.0f);
            g.setColour (colour::bg0);
            g.fillRect (ruler);
            const auto full = regionLow <= 0 && regionHigh >= 127;
            const auto x0 = keyLeft (regionLow), x1 = keyRight (regionHigh);
            g.setColour (full ? colour::bg5 : colour::accent);
            g.fillRect (juce::Rectangle<float> (x0, 1.0f, juce::jmax (2.0f, x1 - x0), ruler.getHeight() - 2.0f));
        }
        // the octaves' names above the keys, as FL (C5 = 60)
        g.setFont (font (theme::px (9.0f), true));
        for (int k = 0; k < 128; k += 12)
        {
            g.setColour (k == root ? colour::textPrimary : colour::textSecondary);
            g.drawText ("C" + juce::String (k / 12), juce::Rectangle<float> (keyLeft (k) + 2.0f, top, w * 3.0f, (float) labelHeight).toNearestInt(),
                        juce::Justification::centredLeft);
        }
        for (int k = 0, white = 0; k < 128; ++k)
            if (! isBlack (k))
            {
                const auto r = juce::Rectangle<float> ((float) (white++) * w, keysTop, w - 1.0f, keysH);
                const auto outside = onRegion && (k < regionLow || k > regionHigh);
                g.setColour (k == root ? colour::accent : k == hover ? juce::Colour (0xffc8ccd4) : outside ? juce::Colour (0xff9a9ea8) : juce::Colour (0xffe6e8ec));
                g.fillRect (r);
            }
        for (int k = 0; k < 128; ++k)
            if (isBlack (k))
            {
                g.setColour (k == root ? colour::accent : k == hover ? colour::bg5 : colour::bg0);
                g.fillRect (juce::Rectangle<float> (keyLeft (k), keysTop, w * 0.64f, keysH * 0.6f));
            }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto onRuler = onRegion && e.position.y < (float) rulerHeight();
        if (const auto k = keyAt (e.position); k != hover || onRuler != hoverRuler)
        {
            hover = k;
            hoverRuler = onRuler;
            if (onRuler)
                setTooltip (tr ("Key region: {0} to {1} (drag to set, double-click for the whole keyboard)",
                                { keyName (regionLow), keyName (regionHigh) }));
            else
                setTooltip (k >= 0 ? tr ("Root note: {0}", { keyName (k) }) : juce::String());
            repaint();
        }
    }
    void mouseExit (const juce::MouseEvent&) override
    {
        hover = -1;
        repaint();
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragFrom = -1;
        if (onRegion && e.position.y < (float) rulerHeight())
        {
            dragFrom = keyAtX (e.position.x + scrollX);
            if (dragFrom >= 0)
                onRegion (dragFrom, dragFrom);
            return;
        }
        if (const auto k = keyAt (e.position); k >= 0 && onPick)
            onPick (k);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragFrom < 0 || ! onRegion)
            return;
        const auto k = keyAtX (e.position.x + scrollX);
        if (k >= 0)
            onRegion (juce::jmin (dragFrom, k), juce::jmax (dragFrom, k));
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (onRegion && e.position.y < (float) rulerHeight())
            onRegion (0, 127);
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        const auto d = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? wheel.deltaX : wheel.deltaY;
        setScroll (scrollX - d * 8.0f * keyW);
    }

    static juce::String keyName (int key)
    {
        return juce::String (notenames::keyName (key)); // Settings › General › Note names (round 165f)
    }

private:
    static constexpr float keyW = 19.0f;          // a white key's width: about five octaves in view (FL's zoom)
    static constexpr int barHeight = 12, labelHeight = 12;

    void scrollBarMoved (juce::ScrollBar*, double newStart) override
    {
        scrollX = (float) newStart;
        repaint();
    }
    void setScroll (float x)
    {
        scrollX = juce::jlimit (0.0f, juce::jmax (0.0f, totalWidth() - (float) getWidth()), x);
        bar.setRangeLimits (0.0, (double) totalWidth());
        bar.setCurrentRange ((double) scrollX, (double) getWidth(), juce::dontSendNotification);
        repaint();
    }
    void centreOn (int key) { setScroll (keyLeft (key) + keyW * 0.5f - (float) getWidth() * 0.5f); }

    static bool isBlack (int k) noexcept
    {
        const auto n = k % 12;
        return n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
    }
    static int whitesBefore (int k) noexcept
    {
        int count = 0;
        for (int i = 0; i < k; ++i)
            count += isBlack (i) ? 0 : 1;
        return count;
    }
    int rulerHeight() const noexcept { return onRegion ? 9 : 0; }
    int keysTopY() const noexcept { return rulerHeight() + labelHeight; }
    float keysBottom() const noexcept { return (float) (getHeight() - barHeight); }
    float totalWidth() const noexcept { return 75.0f * keyW; } // 75 white keys in 0…127

    // (all x below are in "all 128 keys" coordinates: the view's x plus scrollX)
    float keyLeft (int k) const noexcept
    {
        const auto w = keyW;
        return isBlack (k) ? (float) whitesBefore (k) * w - w * 0.32f : (float) whitesBefore (k) * w;
    }
    float keyRight (int k) const noexcept
    {
        const auto w = keyW;
        return isBlack (k) ? keyLeft (k) + w * 0.64f : keyLeft (k) + w;
    }
    // the key under x on the ruler (each key owns its own horizontal span; black keys win where they overlap)
    int keyAtX (float x) const noexcept
    {
        for (int k = 0; k < 128; ++k)
            if (isBlack (k) && x >= keyLeft (k) && x < keyRight (k))
                return k;
        const auto white = (int) std::floor (x / keyW);
        for (int k = 0, n = 0; k < 128; ++k)
            if (! isBlack (k) && n++ == white)
                return k;
        return x < 0.0f ? 0 : 127;
    }
    int keyAt (juce::Point<float> p) const noexcept
    {
        const auto x = p.x + scrollX;
        const auto keysTop = (float) keysTopY();
        if (p.y < (float) rulerHeight())
            return keyAtX (x);
        if (p.y < keysTop || p.y >= keysBottom()) // the octave names, the scroll bar
            return -1;
        if (p.y < keysTop + (keysBottom() - keysTop) * 0.6f)
            for (int k = 0; k < 128; ++k)
                if (isBlack (k) && x >= keyLeft (k) && x < keyRight (k))
                    return k;
        const auto white = (int) std::floor (x / keyW);
        for (int k = 0, n = 0; k < 128; ++k)
            if (! isBlack (k) && n++ == white)
                return k;
        return -1;
    }

    juce::ScrollBar bar { false };
    float scrollX = 0.0f;
    bool needsCentre = true; // the first layout shows the root (C5) in the middle
    int root = 60, hover = -1, dragFrom = -1;
    int regionLow = 0, regionHigh = 127;
    bool hoverRuler = false;
};

// Round 191aa: the buttons FL 2026 puts in a Misc section's title (FL captures misc035_191aa/gui/raw f06, f13): the
// Arpeggiator's six direction buttons (×, ▲, ▼, up-down, sticky up-down, ?) and Tracking's Vol / Key switch. One of a
// radio group; the one on sits in a darker box with the accent colour, as FL's lit one. LYNX's own glyphs.
class TitleSwitchButton final : public juce::Button
{
public:
    enum class Glyph { text, off, up, down, bounce, sticky, random };
    explicit TitleSwitchButton (Glyph g = Glyph::text) : juce::Button ({}), glyph (g) {}
    Glyph glyph;

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        using namespace theme;
        const auto r = getLocalBounds().toFloat();
        const auto on = getToggleState();
        if (on || down)
        {
            g.setColour (colour::bg2);
            g.fillRoundedRectangle (r, 2.0f);
        }
        const auto ink = on ? colour::accent : highlighted ? colour::textPrimary : colour::textSecondary;
        g.setColour (ink);
        if (glyph == Glyph::text)
        {
            const auto text = getButtonText();
            g.setFont (FrameKnob::fittedFont (font (type::body, true), text, r.getWidth() - 2.0f));
            lynx::textcache::drawFittedText (g, text, r.toNearestInt(), juce::Justification::centred, 1, 1.0f);
            return;
        }
        const auto c = r.getCentre();
        const auto u = juce::jmin (r.getWidth(), r.getHeight()) * 0.18f; // the glyph's unit
        auto triangle = [&g, u] (juce::Point<float> at, bool upwards) {
            juce::Path p;
            const auto h = upwards ? -u : u;
            p.addTriangle (at.x - u * 1.1f, at.y - h * 0.5f, at.x + u * 1.1f, at.y - h * 0.5f, at.x, at.y + h * 0.5f);
            g.fillPath (p);
        };
        switch (glyph)
        {
            case Glyph::off:
            {
                juce::Path p;
                p.startNewSubPath (c.x - u * 1.3f, c.y - u * 1.3f);
                p.lineTo (c.x + u * 1.3f, c.y + u * 1.3f);
                p.startNewSubPath (c.x + u * 1.3f, c.y - u * 1.3f);
                p.lineTo (c.x - u * 1.3f, c.y + u * 1.3f);
                g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
                break;
            }
            case Glyph::up: triangle (c, true); break;
            case Glyph::down: triangle (c, false); break;
            case Glyph::bounce:
                triangle (c.translated (0.0f, -u * 0.9f), true);
                triangle (c.translated (0.0f, u * 0.9f), false);
                break;
            case Glyph::sticky:
                g.fillRect (juce::Rectangle<float> (c.x - u * 1.3f, c.y - u * 2.3f, u * 2.6f, 1.2f));
                triangle (c.translated (0.0f, -u * 0.8f), true);
                triangle (c.translated (0.0f, u * 0.8f), false);
                g.fillRect (juce::Rectangle<float> (c.x - u * 1.3f, c.y + u * 2.3f - 1.2f, u * 2.6f, 1.2f));
                break;
            case Glyph::random:
                g.setFont (font (type::body, true));
                g.drawText ("?", r, juce::Justification::centred, false);
                break;
            case Glyph::text: break;
        }
    }
};

class MiscPanel final : public juce::Component,
                        private juce::ChangeListener
{
public:
    static constexpr int preferredWidth = 698, preferredHeight = 488; // = the Sample tab's clip page (558 x 1.25, 390 x 1.25)
    static constexpr int rootOnlyHeight = 180; // round 191v: the Root note section alone

    // rootOnly (round 191v): the Root note section alone, which FL 2026's Sampler shows under its Envelope / instrument page
    // as well as on Misc
    MiscPanel (AudioEngine& e, int c, bool rootOnlyPage = false) : engine (e), channel (c), rootOnly (rootOnlyPage)
    {
        const auto name = [this] { return channelNameOf (engine.getSong(), channel); };
        auto knob = [this] (std::function<ui::ValueSpec()> spec, std::function<double (const ChannelDef&)> get,
                            std::function<void (ChannelDef&, double)> set, const char* caption) {
            auto k = std::make_unique<FrameKnob> (
                engine, std::move (spec), [this, get] { return current() != nullptr ? get (*current()) : 0.0; },
                [this, set] (double v) {
                    if (current() == nullptr)
                        return;
                    engine.editSong ([ch = channel, set, v] (Song& s) {
                        if (ch < (int) s.channels.size())
                            set (s.channels[(std::size_t) ch], v);
                    });
                },
                caption[0] == '@' ? trc (caption) : tr (caption)); // (round 190zg: a short form of its own, "@context: text")
            addAndMakeVisible (*k);
            knobs.push_back (std::move (k));
            return knobs.back().get();
        };

        // FL's "Levels adjustment" (round 190dz; TPluginForm OfsLevelsPanel, channel parameters 0x10 / 0x11): the offsets on
        // top of the channel's own Pan / Volume (those stay on the header), which Automate on an audio clip moves
        pan = knob ([this, name] {
                        auto s = ui::panSpec (name() + " - " + tr ("Panning offset"));
                        s.target = AutomationTarget { AutomationTargetKind::channelAdjust, channel, 0, leveladjust::pan };
                        return s;
                    },
                    [] (const ChannelDef& d) { return (double) d.misc.levels.pan; }, [] (ChannelDef& d, double v) { d.misc.levels.pan = (float) v; },
                    TR_NOOP ("Pan"));
        volume = knob ([this, name] {
                           auto s = ui::percentSpec (name() + " - " + tr ("Volume multiplier"), 1.0);
                           s.maximum = 2.0; // FL: 0…25600, 12800 = 100 % (FL's volume curve, up to +21.6 dB)
                           s.toText = [] (double v) { return juce::String (levelVolumeText ((float) v)); }; // (live check 190ew PL-6)
                           s.target = AutomationTarget { AutomationTargetKind::channelAdjust, channel, 0, leveladjust::volume };
                           return s;
                       },
                       [] (const ChannelDef& d) { return (double) d.misc.levels.volume; },
                       [] (ChannelDef& d, double v) { d.misc.levels.volume = (float) v; }, TR_NOOP ("Vol"));
        // Polyphony
        // round 191aa: FL's Max is a number box (its caption at its left), as Cut / By, Range / Repeat and Echoes
        maxPoly = knob ([name] { return ui::digitWheel (countSpec (name() + " - " + tr ("Maximum polyphony (-- = no limit)"), 64, 0)); },
                        [] (const ChannelDef& d) { return (double) d.maxPolyphony; },
                        [] (ChannelDef& d, double v) { d.maxPolyphony = juce::jlimit (0, 64, juce::roundToInt (v)); }, TR_NOOP ("Max"));
        slide = knob (
            [name] {
                ui::ValueSpec s;
                s.name = name() + " - " + tr ("Portamento time");
                s.maximum = 2.0;
                s.defaultValue = 0.125;
                s.toText = [] (double v) { return tr ("{0} beats", { juce::String (v, 3) }); };
                s.fromText = [] (const juce::String& t) -> std::optional<double> { return t.retainCharacters ("0123456789.,").replaceCharacter (',', '.').getDoubleValue(); };
                return s;
            },
            [] (const ChannelDef& d) { return (double) channelPortamentoBeats (d); },
            [] (ChannelDef& d, double v) { setChannelPortamento (d, channelPortamento (d), (float) v); }, TR_NOOP ("Slide"));
        porta.setButtonText (tr ("Porta"));
        porta.setTooltip (tr ("Portamento: each note glides from the previous one's pitch (the Slide knob sets the time)"));
        porta.onClick = [this] { edit ([on = porta.getToggleState()] (ChannelDef& d) { setChannelPortamento (d, on, channelPortamentoBeats (d)); }); };
        mono.setButtonText (tr ("Mono"));
        mono.setTooltip (tr ("Mono: one voice; a note played over a held one glides to it (Slide time) without a new attack"));
        mono.onClick = [this] { edit ([on = mono.getToggleState()] (ChannelDef& d) { setChannelMono (d, on); }); };
        // Time
        swing = knob ([name] { return ui::percentSpec (name() + " - " + tr ("Swing mix"), 1.0); },
                      [] (const ChannelDef& d) { return (double) d.swingMix; }, [] (ChannelDef& d, double v) { d.swingMix = (float) v; },
                      TR_NOOP ("Swing"));
        // Levels adjustment: Mod X / Mod Y offsets (FL 0x13 / 0x14, ±256) on the channel filter's cutoff / resonance knobs'
        // travel (sampler, synth); the knobs themselves are on the Sampler / Synth pages
        auto offsetSpec = [name] (const char* what) {
            ui::ValueSpec s;
            s.name = name() + " - " + tr (what);
            s.minimum = -1.0;
            s.maximum = 1.0;
            s.defaultValue = 0.0;
            s.toText = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + "%"; };
            s.fromText = [] (const juce::String& t) -> std::optional<double> {
                const auto digits = t.retainCharacters ("-0123456789.,").replaceCharacter (',', '.');
                if (digits.isEmpty())
                    return std::nullopt;
                return digits.getDoubleValue() / 100.0;
            };
            return s;
        };
        modX = knob ([offsetSpec] { return offsetSpec (TR_NOOP ("Modulation X offset")); },
                     [] (const ChannelDef& d) { return (double) d.misc.levels.modX; }, [] (ChannelDef& d, double v) { d.misc.levels.modX = (float) v; },
                     TR_NOOP ("Mod X"));
        modY = knob ([offsetSpec] { return offsetSpec (TR_NOOP ("Modulation Y offset")); },
                     [] (const ChannelDef& d) { return (double) d.misc.levels.modY; }, [] (ChannelDef& d, double v) { d.misc.levels.modY = (float) v; },
                     TR_NOOP ("Mod Y"));
        // Time: Gate and Shift on FL's time-knob scale (REA round 146b)
        auto timeSpec = [name] (const char* what, int maximum, int defaultValue, bool offAtMax) {
            ui::ValueSpec s;
            s.name = name() + " - " + tr (what);
            s.maximum = maximum;
            s.defaultValue = defaultValue;
            s.interval = 1.0;
            s.pixelsForRange = 300.0;
            s.toText = [maximum, offAtMax] (double v) {
                const auto i = juce::roundToInt (v);
                if (offAtMax && i >= maximum)
                    return tr ("Off");
                // steps:ticks, as FL shows them (24 ticks per step)
                const auto ticks = juce::roundToInt (channelmisc::flTimeKnobBeats (i) * 96.0);
                return juce::String (ticks / 24) + ":" + juce::String (ticks % 24).paddedLeft ('0', 2);
            };
            return s;
        };
        timeGate = knob ([timeSpec] {
                             auto s = timeSpec (TR_NOOP ("Gate: long notes are cut to this length (Off = no limit)"), 1446, 1446, true);
                             // round 190zx (FL 2026 capture fl-knobmenu-time-gate-set): FL's Set › 1/4 step .. 4 steps
                             for (const auto& [name, beats] : std::initializer_list<std::pair<const char*, double>> {
                                      { TR_NOOP ("1/4 step"), 1.0 / 16.0 }, { TR_NOOP ("1/2 step"), 1.0 / 8.0 }, { TR_NOOP ("1 step"), 0.25 },
                                      { TR_NOOP ("2 steps"), 0.5 }, { TR_NOOP ("3 steps"), 0.75 }, { TR_NOOP ("4 steps"), 1.0 } })
                                 s.presets.push_back ({ tr (name), (double) channelmisc::flTimeKnobValue (beats) });
                             return s;
                         },
                         [] (const ChannelDef& d) { return d.misc.gateBeats > 0.0f ? (double) channelmisc::flTimeKnobValue (d.misc.gateBeats) : 1446.0; },
                         [] (ChannelDef& d, double v) {
                             const auto i = juce::roundToInt (v);
                             d.misc.gateBeats = i >= 1446 ? 0.0f : (float) std::max (1.0 / 96.0, channelmisc::flTimeKnobBeats (i));
                         },
                         TR_NOOP ("Gate"));
        timeShift = knob ([timeSpec] { return timeSpec (TR_NOOP ("Fine time shift: delays the notes, up to one step"), 1024, 0, false); },
                          [] (const ChannelDef& d) { return (double) channelmisc::flTimeKnobValue (d.misc.shiftBeats); },
                          [] (ChannelDef& d, double v) { d.misc.shiftBeats = (float) channelmisc::flTimeKnobBeats (juce::roundToInt (v)); },
                          TR_NOOP ("Shift"));
        fullPorta.setButtonText (tr ("Full porta"));
        fullPorta.setTooltip (tr ("Full porta: portamento notes ignore the Gate and play their whole length"));
        fullPorta.onClick = [this] { edit ([on = fullPorta.getToggleState()] (ChannelDef& d) { d.misc.fullPorta = on; }); };
        // Vol / Key tracking
        trackVol.setButtonText (tr ("Vol"));
        trackKey.setButtonText (trc ("@key tracking: Key"));
        for (auto* b : { &trackVol, &trackKey })
        {
            b->setClickingTogglesState (true);
            b->setRadioGroupId (146);
            b->onClick = [this] { repaint(); for (auto& k : knobs) k->repaint(); };
            addAndMakeVisible (b);
        }
        trackVol.setTooltip (tr ("Velocity tracking: the note's velocity moves its pan"));
        trackKey.setTooltip (tr ("Keyboard tracking: the note's key moves its pan"));
        trackKey.setToggleState (true, juce::dontSendNotification);
        auto tracking = [this] (ChannelDef& d) -> NoteTracking& { return trackKey.getToggleState() ? d.misc.key : d.misc.velocity; };
        auto trackingOf = [this] (const ChannelDef& d) -> const NoteTracking& { return trackKey.getToggleState() ? d.misc.key : d.misc.velocity; };
        trackPan = knob ([name] { return ui::panSpec (name() + " - " + tr ("Tracking: pan")); },
                         [trackingOf] (const ChannelDef& d) { return (double) trackingOf (d).pan; },
                         [tracking] (ChannelDef& d, double v) { tracking (d).pan = (float) v; }, TR_NOOP ("Pan"));
        trackMid = knob ([this, name] {
                             const auto key = trackKey.getToggleState();
                             // (round 191aa: FL's Mid is a slider under the knobs; its drag over the whole range)
                             auto s = countSpec (name() + " - " + tr ("Tracking: the middle value (no offset)"), key ? 131 : 128, key ? 60 : 100,
                                                 [key] (int v) { return key ? juce::MidiMessage::getMidiNoteName (120 - v, true, true, 5) : juce::String (v); }); // FL: C5 = 60
                             return s;
                         },
                         [trackingOf] (const ChannelDef& d) { return (double) trackingOf (d).mid; },
                         [tracking] (ChannelDef& d, double v) { tracking (d).mid = juce::roundToInt (v); }, TR_NOOP ("Mid"));
        // FL's tracking Mod X / Y (round 151): the notes' Mod X / Y follow the velocity / key like their pan
        trackModX = knob ([name] { return ui::panSpec (name() + " - " + tr ("Tracking: Mod X (the note's filter cutoff / a plugin's MOD X)")); },
                          [trackingOf] (const ChannelDef& d) { return (double) trackingOf (d).modX; },
                          [tracking] (ChannelDef& d, double v) { tracking (d).modX = (float) v; }, TR_NOOP ("Mod X"));
        trackModY = knob ([name] { return ui::panSpec (name() + " - " + tr ("Tracking: Mod Y (the note's filter resonance)")); },
                          [trackingOf] (const ChannelDef& d) { return (double) trackingOf (d).modY; },
                          [tracking] (ChannelDef& d, double v) { tracking (d).modY = (float) v; }, TR_NOOP ("Mod Y"));
        // Echo delay / fat mode
        echoFeed = knob ([name] { return ui::percentSpec (name() + " - " + tr ("Delay feedback (100% = the echoes as loud as the note)"), 0.0); },
                         [] (const ChannelDef& d) { return (double) d.misc.echo.feedback / 2.0; },
                         [] (ChannelDef& d, double v) { d.misc.echo.feedback = (float) (2.0 * v); }, TR_NOOP ("Feed"));
        echoPan = knob ([name] { return ui::panSpec (name() + " - " + tr ("Delay pan: each echo moves this much")); },
                        [] (const ChannelDef& d) { return (double) d.misc.echo.pan; }, [] (ChannelDef& d, double v) { d.misc.echo.pan = (float) v; },
                        TR_NOOP ("@echo knob: Pan")); // (round 190zz: Echo's knobs are narrower now, pl "Pan.")
        echoModX = knob ([name] { return ui::panSpec (name() + " - " + tr ("Delay Mod X: each echo moves the note's Mod X this much")); },
                         [] (const ChannelDef& d) { return (double) d.misc.echo.modX; }, [] (ChannelDef& d, double v) { d.misc.echo.modX = (float) v; },
                         TR_NOOP ("Mod X"));
        echoModY = knob ([name] { return ui::panSpec (name() + " - " + tr ("Delay Mod Y: each echo moves the note's Mod Y this much")); },
                         [] (const ChannelDef& d) { return (double) d.misc.echo.modY; }, [] (ChannelDef& d, double v) { d.misc.echo.modY = (float) v; },
                         TR_NOOP ("Mod Y"));
        echoPitch = knob ([name] {
                              ui::ValueSpec s;
                              s.name = name() + " - " + tr ("Delay pitch: each echo moves this many cents");
                              s.minimum = -1200.0;
                              s.maximum = 1200.0;
                              s.interval = 1.0;
                              s.toText = [] (double v) { return tr ("{0} cents", { juce::String (juce::roundToInt (v)) }); };
                              return s;
                          },
                          [] (const ChannelDef& d) { return (double) d.misc.echo.pitch; }, [] (ChannelDef& d, double v) { d.misc.echo.pitch = (float) v; },
                          TR_NOOP ("Pitch"));
        echoTime = knob ([name] {
                             ui::ValueSpec s;
                             s.name = name() + " - " + tr ("Delay time (steps:ticks)");
                             s.minimum = 1.0;
                             s.maximum = 192.0 * 4.0;
                             s.defaultValue = 144.0;
                             s.interval = 1.0;
                             s.pixelsForRange = 400.0;
                             s.toText = [] (double v) { const auto t = juce::roundToInt (v); return juce::String (t / 48) + ":" + juce::String ((t % 48) / 2).paddedLeft ('0', 2); };
                             return s;
                         },
                         [] (const ChannelDef& d) { return (double) d.misc.echo.timeBeats * 192.0; },
                         [] (ChannelDef& d, double v) { d.misc.echo.timeBeats = (float) (juce::roundToInt (v) / 192.0); }, TR_NOOP ("Time"));
        echoCount = knob ([name] { return ui::digitWheel (countSpec (name() + " - " + tr ("Delay number of echoes"), 10, 4)); },
                          [] (const ChannelDef& d) { return (double) d.misc.echo.echoes; },
                          [] (ChannelDef& d, double v) { d.misc.echo.echoes = juce::jlimit (1, 10, juce::roundToInt (v)); }, TR_NOOP ("Echoes"));
        pingPong.setButtonText (tr ("Ping pong"));
        pingPong.setTooltip (tr ("Ping pong: the echoes' pan bounces off the left and right ends"));
        pingPong.onClick = [this] { edit ([on = pingPong.getToggleState()] (ChannelDef& d) { d.misc.echo.pingPong = on; }); };
        fatMode.setButtonText (tr ("Fat mode"));
        fatMode.setTooltip (tr ("Fat mode: a second, mirrored series of echoes (opposite pan and pitch steps), all at the feedback level"));
        fatMode.onClick = [this] { edit ([on = fatMode.getToggleState()] (ChannelDef& d) { d.misc.echo.fat = on; }); };
        // Root note row: main pitch
        mainPitch.setButtonText (tr ("Enable main pitch"));
        mainPitch.setTooltip (tr ("The channel follows the main pitch (the toolbar's master pitch)"));
        mainPitch.onClick = [this] { edit ([on = mainPitch.getToggleState()] (ChannelDef& d) { d.misc.mainPitch = on; }); };
        // FL's Add to key and Root note keyboard (round 149): a sampler's root moves its pitch, other instruments are
        // transposed by (C5 − root) with Add to key
        addToKey.setButtonText (tr ("Add to key"));
        addToKey.setTooltip (tr ("Add to key: the notes are played the root note's distance from C5 away (instruments that are not samplers)"));
        addToKey.onClick = [this] { edit ([on = addToKey.getToggleState()] (ChannelDef& d) { d.misc.addToKey = on; }); };
        // FL's Root note › Fine tune (round 151 [DATA: .flp event 0x8E, cents]): every note of the channel this many
        // cents away
        fineTune = knob ([name] {
                             ui::ValueSpec s;
                             s.name = name() + " - " + tr ("Fine tuning");
                             s.minimum = -100.0;
                             s.maximum = 100.0;
                             s.interval = 1.0;
                             s.toText = [] (double v) { return tr ("{0} cents", { (v > 0.0 ? "+" : "") + juce::String (juce::roundToInt (v)) }); };
                             return s;
                         },
                         [] (const ChannelDef& d) { return (double) d.misc.fineTune; }, [] (ChannelDef& d, double v) { d.misc.fineTune = (float) v; },
                         TR_NOOP ("Fine tune"));
        rootReset.setButtonText (tr ("Reset"));
        rootReset.setTooltip (tr ("Reset the root note to C5"));
        rootReset.onClick = [this] { if (rootKeys.onPick) rootKeys.onPick (60); };
        addAndMakeVisible (rootReset);
        rootKeys.onPick = [this] (int key) {
            edit ([key] (ChannelDef& d) {
                if (d.instrument == InstrumentKind::sampler)
                {
                    // the sample plays at its own pitch on the root: the pitch moves by the root's change (within ±24)
                    const auto pitch = std::clamp (d.sampler.pitch + (float) (d.misc.rootNote - key), -24.0f, 24.0f);
                    const auto moved = (int) std::lround (pitch - d.sampler.pitch);
                    d.sampler.pitch = pitch;
                    d.misc.rootNote = std::clamp (d.misc.rootNote - moved, 0, 127);
                }
                else
                    d.misc.rootNote = key;
            });
        };
        rootKeys.onRegion = [this] (int low, int high) {
            edit ([low, high] (ChannelDef& d) {
                d.keyLow = juce::jlimit (0, 127, low);
                d.keyHigh = juce::jlimit (d.keyLow, 127, high);
            });
        };
        addAndMakeVisible (addToKey);
        addAndMakeVisible (rootKeys);
        // Arpeggiator: FL's Slide and Chord
        arpSlide.setButtonText (tr ("Slide"));
        arpSlide.setTooltip (tr ("Slide: the arpeggio glides from note to note (instruments that slide)"));
        arpSlide.onClick = [this] { edit ([on = arpSlide.getToggleState()] (ChannelDef& d) { d.arp.slide = on; }); };
        arpChord.addItem (tr ("Auto (sustain)"), 1);
        arpChord.addItem (tr ("None (octaves)"), 2);
        for (const auto& [chordName, intervals] : arpChords())
            arpChord.addItem (tr (chordName), arpChord.getNumItems() + 1);
        arpChord.setTooltip (tr ("Chord: Auto plays the held notes; a chord plays it on the lowest held note"));
        arpChord.onChange = [this] {
            const auto id = arpChord.getSelectedId();
            if (id <= 0)
                return;
            edit ([id] (ChannelDef& d) {
                if (id == 1)
                    d.arp.chord.clear();
                else if (id == 2)
                    d.arp.chord = { 0 };
                else if (id - 3 < (int) arpChords().size())
                    d.arp.chord = arpChords()[(std::size_t) (id - 3)].second;
            });
        };
        for (auto* b : { &fullPorta, &pingPong, &fatMode, &mainPitch, &arpSlide })
            addAndMakeVisible (b);
        addAndMakeVisible (arpChord);
        arpChord.getProperties().set ("lynxFlCombo", true); // FL's small "▸", the text takes the box (round 190zg)
        // Group
        // round 191aa: FL's Cut and By number boxes, one over the other, their captions at their left
        cut = knob ([this, name] { return ui::digitWheel (countSpec (name() + " - " + tr ("Cut: notes of this channel stop the channels cut by this group"),
                                                     juce::jmax (99, current() != nullptr ? current()->cutGroup : 0), 0,
                                                     [this] (int g) { return juce::String (cutGroupText (g, channel)); })); },
                    [] (const ChannelDef& d) { return (double) d.cutGroup; }, [] (ChannelDef& d, double v) { d.cutGroup = juce::jmax (0, juce::roundToInt (v)); },
                    TR_NOOP ("@cut group: Cut"));
        cutBy = knob ([this, name] { return ui::digitWheel (countSpec (name() + " - " + tr ("By: this channel is cut by the channels of this group"),
                                                       juce::jmax (99, current() != nullptr ? current()->cutBy : 0), 0,
                                                       [this] (int g) { return juce::String (cutGroupText (g, channel)); })); },
                      [] (const ChannelDef& d) { return (double) d.cutBy; }, [] (ChannelDef& d, double v) { d.cutBy = juce::jmax (0, juce::roundToInt (v)); },
                      TR_NOOP ("@cut group: By"));
        cutSelf.setButtonText (tr ("Cut self"));
        cutSelf.setClickingTogglesState (true);
        cutSelf.setTooltip (tr ("Cut self: a new note of this channel stops its own sounding note (hi-hats, 808s)"));
        cutSelf.onClick = [this] { edit ([on = cutSelf.getToggleState(), ch = channel] (ChannelDef& d) { setChannelCutsItself (d, ch, on); }); };
        // Arpeggiator
        // round 191aa: FL's six direction buttons in the section's title, in FL's order (off, up, down, up-down (bounce),
        // up-down (sticky), random; FL's hints "Arpeggio direction: ..."), where LYNX had a list box. The values stay
        // LYNX's (and the .flp's): 0 off, 1 up, 2 down, 3 up and down, 4 random, 5 sticky
        {
            using G = TitleSwitchButton::Glyph;
            const std::pair<G, const char*> buttons[arpDirectionCount] { { G::off, TR_NOOP ("Off") }, { G::up, TR_NOOP ("Up") }, { G::down, TR_NOOP ("Down") },
                                                                         { G::bounce, TR_NOOP ("Up and down") }, { G::sticky, TR_NOOP ("Up and down (sticky)") },
                                                                         { G::random, TR_NOOP ("Random") } };
            for (int i = 0; i < arpDirectionCount; ++i)
            {
                auto& b = arpDirections[i];
                b.glyph = buttons[i].first;
                b.setButtonText (tr (buttons[i].second));
                b.setTitle (tr ("Arpeggiator direction: {0}", { tr (buttons[i].second) }));
                b.setTooltip (i == 0 ? tr ("Arpeggiator direction (Off = the notes play as written)") : b.getTitle());
                b.setClickingTogglesState (true);
                b.setRadioGroupId (191);
                b.setWantsKeyboardFocus (false);
                b.onClick = [this, value = arpDirectionValue[i]] { edit ([value] (ChannelDef& c) { c.arp.direction = value; }); };
                addAndMakeVisible (b);
            }
        }
        // round 190zz (owner, 190zx decision A1 b; FL 2026 capture polish035_190zx/raw/fl-knobmenu-arp-time-set.png): FL's
        // Arpeggiator TIME is a knob on FL's time-knob scale (the .flp's arpTime, 1024 = 1 step), its menu with Set › 1/4 step
        // .. 4 steps right after Reset, as the Time GATE knob's; it replaces LYNX's list box (1/4 .. 1/32 + triplets). A value
        // from a file the knob cannot show exactly (a triplet, more than 4 steps) stays as it is until the knob moves
        arpTimeKnob = knob ([this, timeSpec] {
                                const auto* c = current();
                                const auto now = c != nullptr ? channelmisc::flTimeKnobValue (c->arp.stepBeats) : 1024;
                                auto s = timeSpec (TR_NOOP ("Arpeggiator time: the length of each step"), juce::jmax (1446, now), 1024, false);
                                for (const auto& [setName, beats] : std::initializer_list<std::pair<const char*, double>> {
                                         { TR_NOOP ("1/4 step"), 1.0 / 16.0 }, { TR_NOOP ("1/2 step"), 1.0 / 8.0 }, { TR_NOOP ("1 step"), 0.25 },
                                         { TR_NOOP ("2 steps"), 0.5 }, { TR_NOOP ("3 steps"), 0.75 }, { TR_NOOP ("4 steps"), 1.0 } })
                                    s.presets.push_back ({ tr (setName), (double) channelmisc::flTimeKnobValue (beats) });
                                return s;
                            },
                            [] (const ChannelDef& d) { return (double) channelmisc::flTimeKnobValue (d.arp.stepBeats); },
                            [] (ChannelDef& d, double v) {
                                d.arp.stepBeats = (float) std::clamp (channelmisc::flTimeKnobBeats (juce::roundToInt (v)), 1.0 / 192.0, 4.0);
                            },
                            TR_NOOP ("Time"));
        arpRange = knob ([name] { return ui::digitWheel (countSpec (name() + " - " + tr ("Arpeggiator range (octaves)"), 4, 1)); },
                         [] (const ChannelDef& d) { return (double) d.arp.range; },
                         [] (ChannelDef& d, double v) { d.arp.range = juce::jlimit (1, 4, juce::roundToInt (v)); },
                         TR_NOOP ("@arpeggiator knob: Range")); // (round 190zz: four knobs share the row now, it "Est.", ru "Диап.")
        arpGate = knob ([name] {
                            auto s = ui::percentSpec (name() + " - " + tr ("Arpeggio gate (past 100% the next note waits)"), 0.5);
                            s.minimum = 0.05;
                            s.maximum = 128.0 / 48.0;
                            return s;
                        },
                        [] (const ChannelDef& d) { return (double) d.arp.gate; },
                        [] (ChannelDef& d, double v) { d.arp.gate = juce::jlimit (0.05f, 128.0f / 48.0f, (float) v); }, TR_NOOP ("Gate"));
        // FL's Repeat 0 plays the whole chord at once on each step (round 149)
        arpRepeat = knob ([name] { return ui::digitWheel (countSpec (name() + " - " + tr ("Arpeggiator repeat: times the arpeggio plays in an octave before the next one (0: the chord at once)"), 16, 1,
                                                     [] (int i) { return i == 0 ? tr ("Chord") : juce::String (i); })); },
                          [] (const ChannelDef& d) { return (double) d.arp.octaveRepeat; },
                          [] (ChannelDef& d, double v) { d.arp.octaveRepeat = juce::jlimit (0, 16, juce::roundToInt (v)); }, TR_NOOP ("@arpeggiator knob: Repeat")); // (round 190zg: de "Wdh.", fr "Répét.")

        for (auto* b : { &porta, &mono })
            addAndMakeVisible (b);
        addAndMakeVisible (cutSelf);
        // round 191aa: FL's "Chord" caption at the left of its box
        arpChordLabel.setText (tr ("Chord"), juce::dontSendNotification);
        arpChordLabel.setFont (theme::font (theme::type::body));
        arpChordLabel.setColour (juce::Label::textColourId, theme::colour::textPrimary);
        arpChordLabel.setJustificationType (juce::Justification::centredRight);
        arpChordLabel.setBorderSize ({});
        arpChordLabel.setMinimumHorizontalScale (1.0f);
        addAndMakeVisible (arpChordLabel);
        // round 191aa: FL's controls on this page: number boxes, sliders, the disabled ones greyed
        for (auto* k : { maxPoly, cut, cutBy, arpRange, arpRepeat, echoCount })
        {
            k->digitBox = true;
            k->sideCaption = true;
            k->boxWidth = 38;
        }
        for (auto* k : { fineTune, trackMid })
            k->sliderLook = true;
        fineTune->sliderFromCentre = true;
        for (auto& k : knobs)
            k->dimWhenDisabled = true;
        // (FL's empty number box: "---", as the header's TRACK; the hint bar keeps "--" / the group's text)
        maxPoly->boxText = [] (double v) { const auto i = juce::roundToInt (v); return i == 0 ? juce::String ("---") : juce::String (i); };
        for (auto* k : { cut, cutBy })
            k->boxText = [this] (double v) { const auto i = juce::roundToInt (v); return i <= 0 ? juce::String ("---") : juce::String (cutGroupText (i, channel)); };
        // Round 191k-7 (B-LiveMidiVelocity): Live's Velocity device as the channel's Velocity slot, laid out as Live's
        // (the graph, Operation and Mode on the left; Drive, Comp. and Random; Out Hi, Out Low, Range and Lowest)
        {
            auto velKnob = [&, this] (const char* caption, const char* what, double lo, double hi, double def, int decimals,
                                      std::function<double (const VelocityFx&)> get, std::function<void (VelocityFx&, double)> set) {
                auto* k = knob (
                    [name, what, lo, hi, def, decimals] {
                        ui::ValueSpec s;
                        s.name = name() + " - " + tr ("Velocity") + ": " + tr (what);
                        s.minimum = lo;
                        s.maximum = hi;
                        s.defaultValue = def;
                        s.interval = decimals == 0 ? 1.0 : 0.0;
                        s.toText = [decimals] (double v) { return juce::String (v, decimals); };
                        s.fromText = [lo, hi] (const juce::String& t) -> std::optional<double> {
                            const auto digits = t.retainCharacters ("-0123456789.,").replaceCharacter (',', '.');
                            if (digits.isEmpty())
                                return std::nullopt;
                            return juce::jlimit (lo, hi, digits.getDoubleValue());
                        };
                        return s;
                    },
                    [get] (const ChannelDef& d) { return get (d.velocityFx); },
                    [set, decimals] (ChannelDef& d, double v) {
                        if (d.velocityFx.on)
                            set (d.velocityFx, decimals == 0 ? std::round (v) : v);
                    },
                    caption);
                k->setVisible (false);
                return k;
            };
            velDrive = velKnob (TR_NOOP ("Drive"), TR_NOOP ("Drive: pushes the velocities towards the ends of the output range"), -1.0, 1.0, 0.0, 2,
                                [] (const VelocityFx& v) { return (double) v.drive; }, [] (VelocityFx& v, double x) { v.drive = (float) x; });
            velCompand = velKnob (TR_NOOP ("Comp."), TR_NOOP ("Compand: above 0 the velocities spread apart, below 0 they move together"), -1.0, 1.0, 0.0, 2,
                                  [] (const VelocityFx& v) { return (double) v.compand; }, [] (VelocityFx& v, double x) { v.compand = (float) x; });
            velRandom = velKnob (TR_NOOP ("Random"), TR_NOOP ("Random: each note's velocity moves by up to this much"), 0.0, 64.0, 0.0, 0,
                                 [] (const VelocityFx& v) { return (double) v.random; }, [] (VelocityFx& v, double x) { v.random = (float) x; });
            velOutHi = velKnob (TR_NOOP ("Out Hi"), TR_NOOP ("Out Hi: the output velocity of the range's top"), 1.0, 127.0, 127.0, 0,
                                [] (const VelocityFx& v) { return (double) v.outHi; }, [] (VelocityFx& v, double x) { v.outHi = (int) x; });
            velOutLow = velKnob (TR_NOOP ("Out Low"), TR_NOOP ("Out Low: the output velocity of the range's bottom"), 1.0, 127.0, 1.0, 0,
                                 [] (const VelocityFx& v) { return (double) v.outLow; }, [] (VelocityFx& v, double x) { v.outLow = (int) x; });
            velRange = velKnob (TR_NOOP ("Range"), TR_NOOP ("Range: how many input velocities above Lowest the curve spans"), 0.0, 127.0, 127.0, 0,
                                [] (const VelocityFx& v) { return (double) v.range; }, [] (VelocityFx& v, double x) { v.range = (int) x; });
            velLowest = velKnob (TR_NOOP ("Lowest"), TR_NOOP ("Lowest: the lowest input velocity of the range"), 0.0, 127.0, 1.0, 0,
                                 [] (const VelocityFx& v) { return (double) v.lowest; }, [] (VelocityFx& v, double x) { v.lowest = (int) x; });
            for (auto* k : { velRange, velLowest })
                k->digitBox = true;
            velocityGraph.fx = [this] { return current() != nullptr ? current()->velocityFx : VelocityFx {}; };
            velocityGraph.setTooltip (tr ("The input velocity across, the output velocity up (the band: Random)"));
            addChildComponent (velocityGraph);
            velOperationLabel.setText (tr ("Operation"), juce::dontSendNotification);
            velModeLabel.setText (tr ("Mode"), juce::dontSendNotification);
            for (auto* l : { &velOperationLabel, &velModeLabel })
            {
                l->setJustificationType (juce::Justification::centred);
                l->setFont (theme::font (theme::type::caption, true));
                l->setColour (juce::Label::textColourId, theme::colour::textSecondary);
                l->setBorderSize ({});
                addChildComponent (*l);
            }
            velOperation.addItem (tr ("Velocity"), 1);
            velOperation.addItem (tr ("Rel. Vel."), 2);
            velOperation.addItem (tr ("Both"), 3);
            velOperation.setTooltip (tr ("Operation: what the slot changes: the notes' velocity, their release velocity, or both"));
            velOperation.onChange = [this] {
                velocityEdit ([op = velOperation.getSelectedId() - 1] (VelocityFx& v) { v.operation = juce::jlimit (0, 2, op); });
            };
            addChildComponent (velOperation);
            const char* modeNames[3] = { TR_NOOP ("Clip"), TR_NOOP ("Gate"), TR_NOOP ("Fixed") };
            const char* modeTips[3] = { TR_NOOP ("Clip: velocities outside the range take its nearest end"),
                                        TR_NOOP ("Gate: notes whose velocity is outside the range are not played"),
                                        TR_NOOP ("Fixed: every note plays at Out Hi") };
            for (int m = 0; m < 3; ++m)
            {
                velModes[m].setButtonText (tr (modeNames[m]));
                velModes[m].setTooltip (tr (modeTips[m]));
                velModes[m].setClickingTogglesState (false);
                velModes[m].onClick = [this, m] { velocityEdit ([m] (VelocityFx& v) { v.mode = m; }); };
                addChildComponent (velModes[m]);
            }
            velOn.setTooltip (tr ("The Velocity slot on or off (off: the notes play as they are)"));
            velOn.onClick = [this] { velocityEdit ([on = velOn.getToggleState()] (VelocityFx& v) { v.enabled = on; }); };
            addChildComponent (velOn);
            velRemove.setButtonText (juce::String::fromUTF8 ("\xc3\x97"));
            velRemove.setTooltip (tr ("Remove the Velocity slot from this channel"));
            velRemove.onClick = [this] { edit ([] (ChannelDef& d) { d.velocityFx = {}; }); };
            addChildComponent (velRemove);
        }
        if (rootOnly)
            for (auto* child : getChildren())
                child->setVisible (child == &rootReset || child == &mainPitch || child == &addToKey || child == fineTune || child == &rootKeys);
        refresh();
        engine.addChangeListener (this);
        setSize (preferredWidth, rootOnly ? rootOnlyHeight : preferredHeight);
    }

    ~MiscPanel() override { engine.removeChangeListener (this); }

    // Round 191aa (checks): the page's controls in reading order, what each is, its name, enabled / on, where
    std::vector<MiscControlInfo> controlsForCheck()
    {
        refresh();
        std::vector<MiscControlInfo> out;
        auto add = [&out] (const juce::String& id, const juce::String& type, juce::Component& c, const juce::String& tip, bool on = false) {
            out.push_back ({ id, type, tip, c.isEnabled(), on, c.getBounds(), c.isVisible() });
        };
        auto knobInfo = [&add] (const char* id, FrameKnob* k) { add (id, k->controlKind(), *k, k->captionText()); };
        knobInfo ("levels.pan", pan); knobInfo ("levels.vol", volume); knobInfo ("levels.modx", modX); knobInfo ("levels.mody", modY);
        knobInfo ("poly.max", maxPoly); knobInfo ("poly.slide", slide);
        add ("poly.porta", "toggle", porta, porta.getButtonText(), porta.getToggleState());
        add ("poly.mono", "toggle", mono, mono.getButtonText(), mono.getToggleState());
        knobInfo ("time.gate", timeGate); knobInfo ("time.shift", timeShift); knobInfo ("time.swing", swing);
        add ("time.fullporta", "toggle", fullPorta, fullPorta.getButtonText(), fullPorta.getToggleState());
        add ("tracking.vol", "titleButton", trackVol, trackVol.getButtonText(), trackVol.getToggleState());
        add ("tracking.key", "titleButton", trackKey, trackKey.getButtonText(), trackKey.getToggleState());
        knobInfo ("tracking.pan", trackPan); knobInfo ("tracking.modx", trackModX); knobInfo ("tracking.mody", trackModY); knobInfo ("tracking.mid", trackMid);
        knobInfo ("group.cut", cut); knobInfo ("group.by", cutBy);
        add ("group.cutself", "button", cutSelf, cutSelf.getButtonText(), cutSelf.getToggleState());
        for (int i = 0; i < arpDirectionCount; ++i)
            add ("arp.direction" + juce::String (arpDirectionValue[i]), "titleButton", arpDirections[i], arpDirections[i].getTooltip(), arpDirections[i].getToggleState());
        knobInfo ("arp.time", arpTimeKnob); knobInfo ("arp.gate", arpGate); knobInfo ("arp.range", arpRange); knobInfo ("arp.repeat", arpRepeat);
        add ("arp.slide", "toggle", arpSlide, arpSlide.getButtonText(), arpSlide.getToggleState());
        add ("arp.chordlabel", "label", arpChordLabel, arpChordLabel.getText());
        add ("arp.chord", "combo", arpChord, arpChord.getText());
        knobInfo ("echo.feed", echoFeed); knobInfo ("echo.pan", echoPan); knobInfo ("echo.modx", echoModX); knobInfo ("echo.mody", echoModY);
        knobInfo ("echo.pitch", echoPitch); knobInfo ("echo.time", echoTime); knobInfo ("echo.echoes", echoCount);
        add ("echo.pingpong", "toggle", pingPong, pingPong.getButtonText(), pingPong.getToggleState());
        add ("echo.fat", "toggle", fatMode, fatMode.getButtonText(), fatMode.getToggleState());
        add ("root.reset", "button", rootReset, rootReset.getButtonText());
        add ("root.mainpitch", "toggle", mainPitch, mainPitch.getButtonText(), mainPitch.getToggleState());
        add ("root.addtokey", "toggle", addToKey, addToKey.getButtonText(), addToKey.getToggleState());
        knobInfo ("root.finetune", fineTune);
        add ("root.keyboard", "keyboard", rootKeys, {});
        for (const auto& sct : sections)
            out.push_back ({ "section", "title", sct.title, true, false, sct.area.withHeight (24).withWidth (sct.titleIndent), true });
        return out;
    }
    // a value shown in a box (round 191aa checks): the box's text
    juce::String boxTextForCheck (const juce::String& id)
    {
        for (const auto& [name, k] : std::initializer_list<std::pair<const char*, FrameKnob*>> { { "poly.max", maxPoly }, { "group.cut", cut }, { "group.by", cutBy },
                                                                                       { "arp.range", arpRange }, { "arp.repeat", arpRepeat }, { "echo.echoes", echoCount } })
            if (id == name)
                return k->boxTextForCheck();
        return {};
    }
    // a click on an Arpeggiator direction button (FL's order 0..5), as the mouse's (round 191aa checks)
    void clickArpDirectionForCheck (int button)
    {
        if (juce::isPositiveAndBelow (button, arpDirectionCount))
            arpDirections[button].setToggleState (true, juce::sendNotificationSync); // (synchronous: the click and its edit)
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg2);
        constexpr float s = 1.25f;
        for (const auto& [area, title, indent] : sections)
        {
            const auto r = area.toFloat();
            g.setColour (theme::colour::bg3);
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (theme::colour::border);
            g.drawRoundedRectangle (r.reduced(0.5f), 3.0f, 1.0f);
            auto text = title;
            if (&title == &sections[(std::size_t) juce::jmax (0, rootSection)].title && rootSection >= 0 && current() != nullptr)
                text << ": " << RootKeyboard::keyName (current()->misc.rootNote); // FL's "Root note: C5"
            const auto h = 19.0f * s;
            g.setFont (theme::font (juce::jlimit (10.0f, 18.0f, 12.5f * s), true));
            const auto w = (float) indent + (float) lynx::textcache::stringWidth (g.getCurrentFont(), text) + 16.0f * s;
            juce::Path tab;
            tab.startNewSubPath (r.getX(), r.getY());
            tab.lineTo (r.getX() + w, r.getY());
            tab.lineTo (r.getX() + w - h * 0.45f, r.getY() + h);
            tab.lineTo (r.getX(), r.getY() + h);
            tab.closeSubPath();
            g.setColour (theme::colour::bg4);
            g.fillPath (tab);
            g.setColour (theme::colour::textPrimary);
            g.drawText (text, juce::Rectangle<float> (r.getX() + (float) indent + 6.0f * s, r.getY(), w, h), juce::Justification::centredLeft, false);
        }
    }

    void resized() override
    {
        sections.clear();
        auto area = getLocalBounds().reduced (8);
        auto section = [this] (juce::Rectangle<int> r, const juce::String& title, int titleIndent = 0) {
            sections.push_back ({ r, title, titleIndent });
            return r.withTrimmedTop (24).reduced (6, 4);
        };
        constexpr int knobW = 42; // was 50: FL's three-row arrangement needs the knobs closer together
        // round 190oo (WG-31): a caption that does not fit the knob's pitch on one line takes two lines; then every
        // knob row is 6 px taller, so the knobs keep their size and the captions their line. English: no change.
        bool twoLines = false;
        for (const auto& k : knobs)
            twoLines = twoLines || (k->controlKind() == "knob" && k->captionNeedsTwoLines ((float) knobW)); // (round 191aa: boxes, sliders: side captions)
        for (const auto& k : knobs)
        {
            k->twoLineCaption = twoLines;
            k->compactLook = true; // no value line: the caption takes its place right under the dial
        }
        const int knobH = twoLines ? 57 : 51; // 38 px dial + 13 px caption (19 px for two lines)

        // the knobs share the panel's whole width (up to 56 px each), so any spare room becomes space between them
        auto row = [knobH] (juce::Rectangle<int>& r, std::initializer_list<FrameKnob*> ks) {
            auto line = r.removeFromTop (knobH);
            const int pitch = juce::jmin (56, line.getWidth() / (int) ks.size());
            for (auto* k : ks)
                k->setBounds (line.removeFromLeft (pitch));
        };

        // FL's arrangement, in the Sample tab's window: three rows. The last one (Root note) takes all the height left.
        constexpr int gap = 12, panelGap = 6;
        const int row1H = knobH + 54, row2H = 128;

        // round 190zg: a toggle's width from its text (the tick box, its gap, the text: Theme's drawToggleButton), so
        // Polyphony's Porta and Mono both show whole (Mono was "M..."), as FL's do
        const auto bodyFont = theme::font (theme::type::body);
        auto toggleW = [&bodyFont] (const juce::ToggleButton& b) {
            return 16 + 8 + 2 + juce::GlyphArrangement::getStringWidthInt (bodyFont, b.getButtonText()) + 2;
        };
        if (! rootOnly) // (round 191v: the Root note alone on the Sampler's Envelope / instrument page)
        {
            // Round 191aa: FL 2026's control types and places (FL captures misc035_191aa/gui/raw f06, f13): number boxes with
            // their captions at their left (Max; Cut, By; Range, Repeat; Echoes), the Arpeggiator's direction buttons and
            // Tracking's Vol / Key in their section titles, Tracking's Mid and Root note's Fine tune as sliders
            constexpr int titleButtonH = 20, glyphButtonW = 20;
            auto placeTitleButtons = [] (juce::Rectangle<int> box, std::initializer_list<std::pair<juce::Button*, int>> buttons) {
                int x = box.getX() + 4;
                for (const auto& [b, w] : buttons)
                {
                    b->setBounds (x, box.getY() + 2, w, titleButtonH);
                    x += w + 1;
                }
                return x + 2 - box.getX(); // the title's indent
            };
            auto boxRow = [] (juce::Rectangle<int>& r, FrameKnob* k, int h = 26) { k->setBounds (r.removeFromTop (h)); };

            // ---- row 1: Levels adjustment | Polyphony | Time | Tracking ----
            {
                auto top = area.removeFromTop (row1H);
                // Polyphony takes what its toggles need from Tracking, which keeps room for its three knobs and its title switch
                const int trackingRoom = top.getWidth() - (4 * 45 + 12) - 130 - (3 * 45 + 12) - 3 * panelGap;
                const int polyW = juce::jlimit (130, 130 + juce::jmax (0, trackingRoom - (3 * 45 + 12)), 12 + toggleW (porta) + 4 + toggleW (mono));
                {
                    auto levels = section (top.removeFromLeft (4 * 45 + 12), tr ("Levels adjustment"));
                    row (levels, { pan, volume, modX, modY });
                }
                top.removeFromLeft (panelGap);
                {
                    auto poly = section (top.removeFromLeft (polyW), tr ("Polyphony"));
                    // FL: the Max box at the left, SLIDE's knob at the right, Porta and Mono under them
                    auto line = poly.removeFromTop (knobH);
                    slide->setBounds (line.removeFromRight (juce::jmin (50, line.getWidth() / 2)));
                    maxPoly->setBounds (line.withTrimmedRight (4).withSizeKeepingCentre (line.getWidth() - 4, 26).translated (0, -2)); // (on the dials' line)
                    auto toggles = poly.removeFromTop (22);
                    porta.setBounds (toggles.removeFromLeft (juce::jmin (toggles.getWidth() / 2 + 6, toggleW (porta))));
                    toggles.removeFromLeft (4);
                    mono.setBounds (toggles);
                    // round 190zg: where Tracking leaves no more room (ru "Портаменто" / "Моно"), the texts take a smaller size
                    // (Theme's drawToggleButton, down to 9 px) before a "…"
                    for (auto* b : { &porta, &mono })
                        b->getProperties().set ("lynxFitFloor", 9.0f);
                }
                top.removeFromLeft (panelGap);
                {
                    auto time = section (top.removeFromLeft (3 * 45 + 12), tr ("Time"));
                    row (time, { timeGate, timeShift, swing });
                    fullPorta.setBounds (time.removeFromTop (22));
                }
                top.removeFromLeft (panelGap);
                {
                    // FL's title "Vol Key Tracking": Vol and Key switch what the knobs and Mid edit
                    auto switchW = [] (const juce::Button& b) {
                        return (int) std::ceil (textcache::stringWidth (theme::font (theme::type::body, true), b.getButtonText())) + 10;
                    };
                    const auto indent = placeTitleButtons (top, { { &trackVol, switchW (trackVol) }, { &trackKey, switchW (trackKey) } });
                    auto track = section (top, tr ("Tracking"), indent); // takes the rest of the row
                    {
                        // three knobs at the page's knob pitch, from the left
                        auto line = track.removeFromTop (knobH);
                        const int pitch = juce::jmin (50, line.getWidth() / 3);
                        for (auto* k : { trackPan, trackModX, trackModY })
                            k->setBounds (line.removeFromLeft (pitch));
                    }
                    trackMid->setBounds (track.removeFromTop (22));
                }
            }
            area.removeFromTop (gap);

            // ---- row 2: Group | Arpeggiator | Echo delay / fat mode ----
            {
                auto mid = area.removeFromTop (row2H);
                const int echoW = 12 + 6 * 44;
                {
                    auto group = section (mid.removeFromLeft (100), tr ("Group"));
                    boxRow (group, cut);
                    group.removeFromTop (3);
                    boxRow (group, cutBy);
                    group.removeFromTop (8);
                    cutSelf.setBounds (group.removeFromTop (26).reduced (2, 0));
                }
                mid.removeFromLeft (panelGap);
                {
                    auto arpBox = mid.removeFromLeft (mid.getWidth() - panelGap - echoW);
                    std::initializer_list<std::pair<juce::Button*, int>> directionButtons {
                        { &arpDirections[0], glyphButtonW }, { &arpDirections[1], glyphButtonW }, { &arpDirections[2], glyphButtonW },
                        { &arpDirections[3], glyphButtonW }, { &arpDirections[4], glyphButtonW }, { &arpDirections[5], glyphButtonW } };
                    const auto indent = placeTitleButtons (arpBox, directionButtons);
                    auto arp = section (arpBox, tr ("Arpeggiator"), indent);
                    // FL: TIME and GATE knobs, then the Range and Repeat boxes; under them Slide and the Chord box
                    auto line = arp.removeFromTop (knobH);
                    for (auto* k : { arpTimeKnob, arpGate })
                        k->setBounds (line.removeFromLeft (44));
                    line.removeFromLeft (4);
                    auto boxes = line.withSizeKeepingCentre (line.getWidth(), 26).translated (0, -2); // (on the dials' line)
                    arpRange->setBounds (boxes.removeFromLeft (boxes.getWidth() / 2 - 2));
                    boxes.removeFromLeft (4);
                    arpRepeat->setBounds (boxes);
                    arp.removeFromTop (6);
                    auto bottom = arp.removeFromTop (24);
                    arpSlide.setBounds (bottom.removeFromLeft (juce::jmin (bottom.getWidth() / 3, toggleW (arpSlide))));
                    bottom.removeFromLeft (6);
                    // the Chord box keeps room for its longest item; the caption takes the rest (smaller first: its label's scale)
                    int longest = 0;
                    for (int i = 0; i < arpChord.getNumItems(); ++i)
                        longest = juce::jmax (longest, juce::GlyphArrangement::getStringWidthInt (bodyFont, arpChord.getItemText (i)));
                    const int captionW = juce::jlimit (24, 70, juce::GlyphArrangement::getStringWidthInt (bodyFont, arpChordLabel.getText()) + 6);
                    const int comboW = juce::jmin (bottom.getWidth() - captionW, longest + 2 + 7 + 6 + 3 + 6); // (text, FL's "▸" and its gaps)
                    arpChord.setBounds (bottom.removeFromRight (comboW).reduced (0, 1));
                    arpChordLabel.setBounds (bottom.withTrimmedRight (5));
                }
                mid.removeFromLeft (panelGap);
                {
                    auto echo = section (mid, tr ("Echo delay / fat mode")); // takes the rest of the row
                    {
                        // FL's six knobs (round 151 added Mod X / Y); the Echoes box is under them
                        auto line = echo.removeFromTop (knobH);
                        const auto w = juce::jmin (56, line.getWidth() / 6);
                        for (auto* k : { echoFeed, echoPan, echoModX, echoModY, echoPitch, echoTime })
                            k->setBounds (line.removeFromLeft (w));
                    }
                    echo.removeFromTop (2);
                    auto rest = echo.removeFromTop (44);
                    // Ping pong and Fat mode one over the other at the right, as FL's
                    auto right = rest.removeFromRight (juce::jmin (rest.getWidth() / 2, juce::jmax (toggleW (pingPong), toggleW (fatMode))));
                    const int toggleH = juce::jmin (22, right.getHeight() / 2); // (both the same size, whatever the knob row took)
                    pingPong.setBounds (right.removeFromTop (toggleH));
                    fatMode.setBounds (right.removeFromTop (toggleH));
                    rest.removeFromRight (6);
                    const int echoesW = juce::jmin (rest.getWidth(), echoCount->sideCaptionWidth() + echoCount->boxWidth + 4);
                    echoCount->setBounds (rest.removeFromLeft (echoesW).withSizeKeepingCentre (echoesW, 26));
                }
            }
            area.removeFromTop (gap);

        }
        // ---- row 3 (round 191k-7): the channel's Velocity slot at the right of the Root note, while it has one ----
        if (velocityShown && ! rootOnly)
        {
            // the left column fits the Operation box's longest choice (its text inset and arrow: Theme.cpp positionComboBoxText)
            // and the Mode buttons
            int leftW = 66;
            {
                velOperation.setSize (juce::jmax (66, velOperation.getWidth()), 20); // (its font follows its height: Theme.cpp getComboBoxFont)
                const auto comboFont = getLookAndFeel().getComboBoxFont (velOperation);
                for (int i = 0; i < velOperation.getNumItems(); ++i)
                    leftW = juce::jmax (leftW, (int) std::ceil (juce::GlyphArrangement::getStringWidth (comboFont, velOperation.getItemText (i))) + 44);
                for (auto& b : velModes) // (and the Mode buttons' words: ru "Фиксировано")
                    leftW = juce::jmax (leftW, (int) std::ceil (juce::GlyphArrangement::getStringWidth (comboFont, b.getButtonText())) + 20);
                leftW = juce::jmin (leftW, 110);
            }
            auto vel = section (area.removeFromRight (206 + leftW - 66), tr ("Velocity"));
            {
                const auto& box = sections.back().area;
                velRemove.setBounds (box.getRight() - 24, box.getY() + 3, 20, 18);
                velOn.setBounds (box.getRight() - 48, box.getY() + 2, 22, 20);
            }
            area.removeFromRight (panelGap);
            auto left = vel.removeFromLeft (leftW);
            velocityGraph.setBounds (left.removeFromTop (60).withSizeKeepingCentre (60, 60));
            left.removeFromTop (4);
            velOperationLabel.setBounds (left.removeFromTop (14));
            velOperation.setBounds (left.removeFromTop (20));
            left.removeFromTop (3);
            velModeLabel.setBounds (left.removeFromTop (14));
            for (auto& b : velModes)
            {
                b.setBounds (left.removeFromTop (18).reduced (4, 0));
                left.removeFromTop (2);
            }
            vel.removeFromLeft (6);
            auto middle = vel.removeFromLeft (knobW + 10);
            for (auto* k : { velDrive, velCompand, velRandom })
                k->setBounds (middle.removeFromTop (knobH).withSizeKeepingCentre (knobW + 6, knobH));
            vel.removeFromLeft (4);
            for (auto* k : { velOutHi, velOutLow, velRange, velLowest })
                k->setBounds (vel.removeFromTop (k == velRange || k == velLowest ? 42 : knobH).withSizeKeepingCentre (knobW + 12, k == velRange || k == velLowest ? 42 : knobH));
        }

        // ---- row 3: Root note: the controls together on the left (as FL), the keyboard under them ----
        {
            auto rootRow = section (area, tr ("Root note"));
            rootSection = (int) sections.size() - 1;
            // (round 191aa: FL's Fine tune slider on the buttons' line, so the strip is one line high)
            auto strip = rootRow.removeFromTop (30);
            rootRow.removeFromTop (4);
            auto line = strip.withSizeKeepingCentre (strip.getWidth(), 22);
            line.removeFromLeft (10);
            const auto resetWidth = theme::buttonWidth (rootReset, 50, 96); // long "Reset" translations
            rootReset.setBounds (line.removeFromLeft (resetWidth));
            line.removeFromLeft (10);
            mainPitch.setBounds (line.removeFromLeft (106));
            line.removeFromLeft (4);
            addToKey.setBounds (line.removeFromLeft (76));
            line.removeFromLeft (12);
            const int fineW = juce::jmin (line.getWidth(), fineTune->sideCaptionWidth() + 150);
            fineTune->setBounds (line.removeFromLeft (fineW).withSizeKeepingCentre (fineW, 26));
            rootKeys.setBounds (rootRow.reduced (4, 2));
        }
    }

private:
    // LYNX's chord choices for the arpeggiator (the piano roll's chord stamps)
    static const std::vector<std::pair<const char*, std::vector<int>>>& arpChords()
    {
        static const std::vector<std::pair<const char*, std::vector<int>>> chords {
            { TR_NOOP ("Major"), { 0, 4, 7 } }, { TR_NOOP ("Minor"), { 0, 3, 7 } }, { "Dim", { 0, 3, 6 } }, { "Aug", { 0, 4, 8 } },
            { "Sus2", { 0, 2, 7 } }, { "Sus4", { 0, 5, 7 } }, { "7", { 0, 4, 7, 10 } }, { "Maj7", { 0, 4, 7, 11 } },
            { "m7", { 0, 3, 7, 10 } }, { "m9", { 0, 3, 7, 10, 14 } }, { TR_NOOP ("Octave"), { 0, 12 } },
        };
        return chords;
    }

    const ChannelDef* current() const
    {
        const auto& channels = engine.getSong().channels;
        return channel >= 0 && channel < (int) channels.size() ? &channels[(std::size_t) channel] : nullptr;
    }

    void edit (std::function<void (ChannelDef&)> change)
    {
        if (updating || current() == nullptr)
            return;
        engine.editSong ([ch = channel, change] (Song& s) {
            if (ch < (int) s.channels.size())
                change (s.channels[(std::size_t) ch]);
        });
    }

    void refresh()
    {
        const auto* c = current();
        if (c == nullptr)
            return;
        updating = true;
        // round 191k-7: the Velocity slot's section shows while the channel has one
        if (! rootOnly && c->velocityFx.on != velocityShown)
        {
            velocityShown = c->velocityFx.on;
            for (juce::Component* comp : { (juce::Component*) &velocityGraph, (juce::Component*) &velOperationLabel, (juce::Component*) &velModeLabel,
                                           (juce::Component*) &velOperation, (juce::Component*) &velOn, (juce::Component*) &velRemove,
                                           (juce::Component*) velDrive, (juce::Component*) velCompand, (juce::Component*) velRandom,
                                           (juce::Component*) velOutHi, (juce::Component*) velOutLow, (juce::Component*) velRange,
                                           (juce::Component*) velLowest, (juce::Component*) &velModes[0], (juce::Component*) &velModes[1],
                                           (juce::Component*) &velModes[2] })
                comp->setVisible (velocityShown);
            resized();
        }
        if (velocityShown)
        {
            const auto& v = c->velocityFx;
            velOperation.setSelectedId (juce::jlimit (0, 2, v.operation) + 1, juce::dontSendNotification);
            for (int m = 0; m < 3; ++m)
                velModes[m].setToggleState (v.mode == m, juce::dontSendNotification);
            velOn.setToggleState (v.enabled, juce::dontSendNotification);
            velocityGraph.repaint();
        }
        porta.setToggleState (channelPortamento (*c), juce::dontSendNotification);
        porta.setEnabled (channelHasPortamento (*c));
        // round 191aa: FL greys SLIDE until Porta or Mono is on (FL 2026, Sampler and VST channel: gui/raw f07-f09, f14-f15)
        slide->setEnabled (channelHasPortamento (*c) && (channelPortamento (*c) || channelMono (*c)));
        mono.setToggleState (channelMono (*c), juce::dontSendNotification);
        mono.setEnabled (channelHasMono (*c));
        cutSelf.setToggleState (channelCutsItself (*c), juce::dontSendNotification);
        for (int i = 0; i < arpDirectionCount; ++i)
            arpDirections[i].setToggleState (arpDirectionValue[i] == juce::jlimit (0, 5, c->arp.direction), juce::dontSendNotification);
        fullPorta.setToggleState (c->misc.fullPorta, juce::dontSendNotification);
        pingPong.setToggleState (c->misc.echo.pingPong, juce::dontSendNotification);
        fatMode.setToggleState (c->misc.echo.fat, juce::dontSendNotification);
        mainPitch.setToggleState (c->misc.mainPitch, juce::dontSendNotification);
        addToKey.setToggleState (c->misc.addToKey, juce::dontSendNotification);
        addToKey.setEnabled (c->instrument != InstrumentKind::sampler);
        rootKeys.setRoot (c->misc.rootNote);
        rootKeys.setRegion (c->keyLow, c->keyHigh);
        arpSlide.setToggleState (c->arp.slide, juce::dontSendNotification);
        // round 191aa: FL keeps Levels adjustment's MOD X / MOD Y live on every channel (Sampler, 3x Osc, SoundFont, a VST);
        // LYNX greyed them but on the Synth and the Sampler, though 3x Osc, DX10, BeepMap and Granulizer read them too
        modX->setEnabled (true);
        modY->setEnabled (true);
        {
            auto chordId = c->arp.chord.empty() ? 1 : (c->arp.chord == std::vector<int> { 0 } ? 2 : 0);
            for (int i = 0; chordId == 0 && i < (int) arpChords().size(); ++i)
                if (arpChords()[(std::size_t) i].second == c->arp.chord)
                    chordId = i + 3;
            arpChord.setSelectedId (chordId, juce::dontSendNotification);
            if (chordId == 0)
                arpChord.setText (tr ("Chord from FL"), juce::dontSendNotification);
        }
        updating = false;
        repaint();
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }

    AudioEngine& engine;
    int channel;
    bool updating = false;
    std::vector<std::unique_ptr<FrameKnob>> knobs;
    FrameKnob *pan = nullptr, *volume = nullptr, *maxPoly = nullptr, *slide = nullptr, *swing = nullptr, *cut = nullptr, *cutBy = nullptr,
              *arpRange = nullptr, *arpGate = nullptr, *arpRepeat = nullptr, *modX = nullptr, *modY = nullptr, *timeGate = nullptr,
              *timeShift = nullptr, *trackPan = nullptr, *trackMid = nullptr, *echoFeed = nullptr, *echoPan = nullptr, *echoPitch = nullptr,
              *echoTime = nullptr, *echoCount = nullptr, *trackModX = nullptr, *trackModY = nullptr, *echoModX = nullptr, *echoModY = nullptr,
              *fineTune = nullptr;
    juce::ToggleButton porta, mono, fullPorta, pingPong, fatMode, mainPitch, arpSlide, addToKey;
    RootKeyboard rootKeys;
    juce::TextButton rootReset;
    int rootSection = -1;
    TitleSwitchButton trackVol, trackKey; // (round 191aa: FL's Vol / Key switch in the Tracking title)
    juce::ComboBox arpChord;
    juce::Label arpChordLabel;
    juce::TextButton cutSelf;
    // round 191aa: FL's direction buttons (was a list box), in FL's order; the arp.direction value of each
    static constexpr int arpDirectionCount = 6;
    static constexpr int arpDirectionValue[arpDirectionCount] { 0, 1, 2, 3, 5, 4 };
    TitleSwitchButton arpDirections[arpDirectionCount];
    FrameKnob* arpTimeKnob = nullptr; // (round 190zz: FL's TIME knob, was a list box)
    // a section: its box, its title, and the room its title buttons take before the title (round 191aa)
    struct Section
    {
        juce::Rectangle<int> area;
        juce::String title;
        int titleIndent = 0;
    };
    std::vector<Section> sections;
    // round 191k-7: the Velocity slot's section (only while the channel has one)
    bool velocityShown = false;
    const bool rootOnly = false;
    VelocityFxGraph velocityGraph;
    FrameKnob *velDrive = nullptr, *velCompand = nullptr, *velRandom = nullptr, *velOutHi = nullptr, *velOutLow = nullptr,
              *velRange = nullptr, *velLowest = nullptr;
    juce::Label velOperationLabel, velModeLabel;
    juce::ComboBox velOperation;
    juce::TextButton velModes[3];
    juce::ToggleButton velOn;
    juce::TextButton velRemove;

    void velocityEdit (std::function<void (VelocityFx&)> change)
    {
        edit ([change] (ChannelDef& d) {
            if (d.velocityFx.on)
                change (d.velocityFx);
        });
    }
};

// FL's preset arrows of a generator's window (round 167o, issue #24; FL's TPluginForm NextPrevPreset, FLEngine
// 0x12b6c70): ◀ name ▶ over the .fst presets of the plugin's folder (FL's factory folder and the user's, subfolders
// too) in FL's order; no preset yet: ▶ the first, ◀ the last; both wrap. The step loads the preset into the channel
// (one undo step), names the channel after it and says "n / N" in the hint bar, as FL. A click on the name lists them.
class ChannelPresetBar final : public juce::Component
{
public:
    // after a preset is loaded (the channel's old name, the preset's): the window refreshes its page and title
    std::function<void (const juce::String&, const juce::String&)> onLoaded;

    // `inPage` (round 192c, Helix's page): a second box inside the instrument's page. It shows and works the window's own
    // bar, so both have one list, one place in it and one name; in a page without such a window it works by itself
    ChannelPresetBar (AudioEngine& e, int c, bool inPage = false) : engine (e), channel (c), follower (inPage)
    {
        for (auto* b : { &prev, &next })
        {
            b->setTooltip (b == &prev ? tr ("Previous preset") : tr ("Next preset"));
            b->setWantsKeyboardFocus (false);
            addAndMakeVisible (*b);
        }
        prev.onClick = [this] { step (-1); };
        next.onClick = [this] { step (1); };
        ui::setHint (*this, tr ("Presets: [LMB] the list, the arrows load the previous / next one"));
        // (--demo and the pictures find them)
        prev.setComponentID (follower ? "helixpreset.previous" : "channelpreset.previous");
        next.setComponentID (follower ? "helixpreset.next" : "channelpreset.next");
        if (! follower)
            list(); // (round 190mc: the window opens showing its channel's preset, not "Presets" until the first click)
    }
    // the bar that has the list: this one, or for a box in a page the window's
    ChannelPresetBar& lead();

    // Whether this channel's instrument has an FL preset folder (the bar is shown only then)
    static bool wanted (const AudioEngine& engine, int channel)
    {
        const auto& song = engine.getSong();
        if (! juce::isPositiveAndBelow (channel, (int) song.channels.size()))
            return false;
        const auto kind = song.channels[(std::size_t) channel].instrument;
        return ! natives::presetFolderOf (kind).empty() || banks::hasBank (kind);
    }

    bool isTitleLook() const noexcept { return titleLook; }
    // Round 190in (design190ia FW-5): in a window's title bar the bar is FL's — the preset's name, dim, then ◀ ▶ at the
    // right, no box
    void setTitleLook (bool shouldBe)
    {
        titleLook = shouldBe;
        prev.setVisible (! titleLook);
        next.setVisible (! titleLook);
        setRepaintsOnMouseActivity (titleLook);
        resized();
        repaint();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        if (titleLook)
        {
            nextArea = r.removeFromRight (16);
            prevArea = r.removeFromRight (16);
            nameArea = r.withTrimmedRight (4);
            return;
        }
        prev.setBounds (r.removeFromLeft (24));
        next.setBounds (r.removeFromRight (24));
        nameArea = r.reduced (4, 0);
    }

    void paint (juce::Graphics& g) override
    {
        if (titleLook)
        {
            using namespace theme;
            const auto mouse = getMouseXYRelative();
            const auto over = isMouseOver();
            g.setColour (over && nameArea.contains (mouse) ? colour::textPrimary : colour::textSecondary);
            // (round 190zp-a, text-fit gate: "Pr…" in a narrow title: the 7 px floor first; the "Presets" placeholder is left
            // out where even that does not fit, the arrows stay)
            const auto shown = current >= 0 ? currentName : tr ("Presets");
            if (current >= 0 || textcache::stringWidth (font (px (7.0f)), shown) <= (float) nameArea.getWidth()) // (round 191i, 224258: px)
                ui::drawFittingText (g, shown, nameArea.toFloat(), juce::Justification::centredRight, font (type::small), px (7.0f));
            for (const auto left : { true, false })
            {
                const auto r = (left ? prevArea : nextArea).toFloat();
                juce::Path p;
                p.addTriangle (left ? 3.0f : -3.0f, -4.5f, left ? 3.0f : -3.0f, 4.5f, left ? -3.0f : 3.0f, 0.0f);
                p.applyTransform (juce::AffineTransform::translation (r.getCentreX(), r.getCentreY()));
                g.setColour (over && r.contains (mouse.toFloat()) ? colour::accent : colour::textPrimary);
                g.fillPath (p);
            }
            return;
        }
        g.setColour (theme::colour::bg2);
        g.fillRoundedRectangle (nameArea.toFloat(), theme::radius::sm);
        g.setColour (current >= 0 ? theme::colour::textPrimary : theme::colour::textSecondary);
        // (round 190zx, text-fit gate: "Pr..." in the narrow box of a small channel window: as the title look, the 7 px
        // floor first and the "Presets" placeholder left out where even that does not fit)
        auto inner = nameArea.reduced (6, 0).toFloat();
        if (follower) // (the page's box: the arrow says that it opens a list)
        {
            auto& bar = lead();
            (void) bar.list();
            const auto arrow = inner.removeFromRight (12.0f);
            juce::Path p;
            p.addTriangle (arrow.getRight() - 8.0f, arrow.getCentreY() - 2.0f, arrow.getRight(), arrow.getCentreY() - 2.0f, arrow.getRight() - 4.0f, arrow.getCentreY() + 2.5f);
            g.setColour (theme::colour::textSecondary);
            g.fillPath (p);
            g.setColour (theme::colour::textPrimary);
            ui::drawFittingText (g, bar.current >= 0 ? bar.currentName : tr ("Presets"), inner, juce::Justification::centred, theme::font (12.5f), theme::px (7.0f));
            return;
        }
        const auto shown = current >= 0 ? currentName : tr ("Presets");
        if (current >= 0 || textcache::stringWidth (theme::font (theme::px (7.0f)), shown) <= inner.getWidth()) // (round 191i, 224258: px)
            ui::drawFittingText (g, shown, inner, juce::Justification::centredLeft, theme::font (theme::type::body), theme::px (7.0f));
    }

    void mouseMove (const juce::MouseEvent&) override
    {
        if (titleLook)
            repaint(); // (the hovered part: the name, ◀ or ▶)
    }

    // Round 190mc (discussion #202: "it randomly changes mode when you swap between Transistor Bass instances"): a click
    // that only brings another channel's window to the front (its title bar, where ◀ ▶ sit at the right) loads nothing;
    // ◀ ▶ step only when the press and the release are on the same arrow
    void mouseDown (const juce::MouseEvent& e) override
    {
        pressedPart = partAt (e.getPosition());
        armed = true;
        if (auto* window = findParentComponentOfClass<juce::DocumentWindow>())
            if (const auto at = (juce::uint32) (juce::int64) window->getProperties().getWithDefault ("lynxFrontAt", 0); at != 0)
                armed = juce::Time::getMillisecondCounter() - at > 300;
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseWasDraggedSinceMouseDown() || ! armed || partAt (e.getPosition()) != pressedPart)
            return;
        if (pressedPart == 1)
            step (-1);
        else if (pressedPart == 2)
            step (1);
        else if (pressedPart == 3)
            showMenu();
    }

    int partAt (juce::Point<int> p) const
    {
        if (titleLook && prevArea.contains (p))
            return 1;
        if (titleLook && nextArea.contains (p))
            return 2;
        return nameArea.contains (p) ? 3 : 0;
    }

private:
    const ChannelDef* def() const
    {
        const auto& song = engine.getSong();
        return juce::isPositiveAndBelow (channel, (int) song.channels.size()) ? &song.channels[(std::size_t) channel] : nullptr;
    }

    const std::vector<presetcycle::Preset>& list()
    {
        const auto* d = def();
        const auto kind = d != nullptr ? d->instrument : InstrumentKind::synth;
        if (! loaded || kind != listedKind)
        {
            const auto folder = natives::presetFolderOf (kind);
            presets = folder.empty() ? std::vector<presetcycle::Preset>()
                                     : presetcycle::listPresets (presetcycle::pluginPresetFolders (flStudioAccess().roots, true, folder),
                                                                 natives::presetExtensionOf (kind)); // (issue #288: .tbio, .gmsynth, .mrp too)
            // LYNX's own bank after FL's presets (round 168n): the only presets without FL Studio
            const auto& bank = banks::bankOf (kind);
            for (int i = 0; i < (int) bank.size(); ++i)
                presets.push_back ({ banks::pathOf (i), banks::relativeOf (bank[(std::size_t) i]), bank[(std::size_t) i].name });
            // the user's own presets last (round 190fs): "Your presets" in the menu, the arrows go through them too
            userFrom = (int) presets.size();
            for (const auto& f : genpresetui::userPresets (kind))
                presets.push_back ({ f.getFullPathName().toStdString(), {}, f.getFileNameWithoutExtension().toStdString() });
            listedKind = kind;
            loaded = true;
            current = d != nullptr ? presetcycle::indexOfName (presets, d->name) : -1; // (a channel named after its preset)
            currentName = current >= 0 ? lynx::utf8text::toJuce (presets[(std::size_t) current].name) : juce::String();
        }
        return presets;
    }

    void step (int delta)
    {
        if (auto& bar = lead(); &bar != this)
        {
            bar.step (delta);
            repaint();
            return;
        }
        const auto& all = list();
        const auto count = (int) all.size();
        // FL's next index; a preset LYNX can't read (an unknown or damaged state) is passed over in the same
        // direction, so the arrows keep going
        auto at = presetcycle::step (current, delta, count);
        for (int tries = 0; at >= 0 && tries < count; ++tries)
        {
            if (load (at, tries == count - 1))
                return;
            at = presetcycle::step (at, delta, count);
        }
    }

    bool load (int index, bool reportFailure = true)
    {
        const auto& all = list();
        const auto* d = def();
        if (d == nullptr || ! juce::isPositiveAndBelow (index, (int) all.size()))
            return false;
        const auto& preset = all[(std::size_t) index];
        const auto bankIndex = banks::indexOfPath (preset.path);
        std::optional<ChannelDef> changed;
        if (index >= userFrom) // one of the user's own presets (round 190fs)
        {
            if (const auto own = genpresetui::read (juce::File (lynx::utf8text::toJuce (preset.path))))
                changed = genpresets::withPreset (*d, *own);
        }
        else
            changed = bankIndex >= 0 ? banks::withPreset (*d, bankIndex) : natives::withPreset (*d, preset.path, preset.name, flStudioAccess());
        if (! changed)
        {
            if (reportFailure)
                ui::postHint ({ tr ("This preset could not be read: {0}", { lynx::utf8text::toJuce (preset.name) }), {} }, 2500);
            current = index; // (the next step goes on from it)
            return false;
        }
        const auto kind = d->instrument;
        const auto oldName = lynx::utf8text::toJuce (d->name);
        engine.editSong ([ch = channel, kind, c = std::move (*changed)] (Song& s) {
            if (ch < (int) s.channels.size() && s.channels[(std::size_t) ch].instrument == kind)
                s.channels[(std::size_t) ch] = c;
        });
        if (onLoaded != nullptr)
            onLoaded (oldName, lynx::utf8text::toJuce (preset.name));
        current = index;
        currentName = lynx::utf8text::toJuce (preset.name);
        ui::postHint ({ currentName, juce::String (presetcycle::positionText (index, (int) all.size())) }, 2500);
        repaint();
        return true;
    }

    void showMenu()
    {
        buildMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
    }

public:
    juce::PopupMenu buildMenu()
    {
        if (auto& bar = lead(); &bar != this)
            return bar.buildMenu();
        refreshUserPresets(); // (another channel's window may have saved or deleted one)
        const auto& all = list();
        juce::PopupMenu menu;
        std::map<std::string, juce::PopupMenu> folders;
        std::vector<std::string> order;
        for (int i = 0; i < juce::jmin (userFrom, (int) all.size()); ++i)
        {
            const auto& rel = all[(std::size_t) i].relative;
            const auto slash = rel.find_last_of ('/');
            const auto folder = slash == std::string::npos ? std::string() : rel.substr (0, slash);
            if (folders.find (folder) == folders.end())
                order.push_back (folder);
            folders[folder].addItem (lynx::utf8text::toJuce (all[(std::size_t) i].name), true, i == current, [this, i] { load (i); });
        }
        for (const auto& folder : order)
            if (folder.empty())
                for (juce::PopupMenu::MenuItemIterator it (folders[folder]); it.next();)
                    menu.addItem (it.getItem());
            else
                menu.addSubMenu (lynx::utf8text::toJuce (folder), folders[folder]);
        if (menu.getNumItems() == 0 && userFrom >= (int) all.size())
            menu.addItem (tr ("No presets found (they come with FL Studio)"), false, false, [] {});
        addUserItems (menu);
        return menu;
    }

    // Round 190fs: the user's own presets of this generator, with the items the hosted plugins' and the mixer effects'
    // preset menus have (Save preset..., Your presets, Delete preset, Show the presets folder). FL's wrapper saves a
    // generator's settings with "Save preset as..." (PluginMenu SaveStateMenu); LYNX's channel window has no wrapper
    // menu, so the item is in the preset box, as in the other LYNX preset menus.
    void addUserItems (juce::PopupMenu& menu)
    {
        const auto& all = list();
        const auto* d = def();
        if (d == nullptr || ! genpresets::canSave (d->instrument))
            return;
        if (userFrom < (int) all.size())
        {
            menu.addSectionHeader (tr ("Your presets"));
            for (int i = userFrom; i < (int) all.size(); ++i)
                menu.addItem (lynx::utf8text::toJuce (all[(std::size_t) i].name), true, i == current, [this, i] { load (i); });
        }
        menu.addSeparator();
        menu.addItem (tr ("Save preset..."), [safe = juce::Component::SafePointer<ChannelPresetBar> (this)] {
            if (safe != nullptr)
                safe->saveAs();
        });
        if (current >= userFrom && current < (int) all.size())
        {
            const juce::File file (lynx::utf8text::toJuce (all[(std::size_t) current].path));
            menu.addItem (tr ("Delete preset \"{0}\"", { file.getFileNameWithoutExtension() }),
                          [safe = juce::Component::SafePointer<ChannelPresetBar> (this), file] {
                              file.deleteFile();
                              if (safe != nullptr)
                                  safe->relist ({});
                          });
        }
        const auto kind = d->instrument;
        menu.addItem (tr ("Show the presets folder"), [kind] { genpresetui::reveal (genpresetui::folderFor (kind)); });
        addSpareItems (menu);
    }

    // Round 190yq (ledger C-pluginWrapper b68312): FL's wrapper "Spare state" section [PluginMenu Sparestate1] for the
    // built-in generators too (the hosted plugins have it since round 190df, the mixer slots too): Store keeps
    // the generator's sound (genpresets::soundOf), Flip swaps it with the sound now playing, one undo step. Kept for the
    // session per channel, as FL keeps it per plugin; the channel's name and own settings stay.
    void addSpareItems (juce::PopupMenu& menu)
    {
        const auto* d = def();
        if (d == nullptr)
            return;
        auto& kept = spareSounds();
        const auto it = kept.find (channel);
        const auto has = it != kept.end() && it->second.kind == d->instrument;
        menu.addSectionHeader (tr ("Spare state"));
        menu.addItem (tr ("Store in spare state"), [safe = juce::Component::SafePointer<ChannelPresetBar> (this)] {
            if (safe != nullptr)
                safe->storeSpare();
        });
        menu.addItem (tr ("Flip with spare state"), has, false, [safe = juce::Component::SafePointer<ChannelPresetBar> (this)] {
            if (safe != nullptr)
                safe->flipSpare();
        });
    }

    void storeSpare()
    {
        if (const auto* now = def())
            spareSounds()[channel] = { now->name, now->instrument, genpresets::soundOf (*now) };
    }

    void flipSpare()
    {
        const auto* now = def();
        auto& all = spareSounds();
        const auto at = all.find (channel);
        if (now == nullptr || at == all.end() || at->second.kind != now->instrument)
            return;
        auto spare = at->second;
        spare.name = now->name; // (the channel keeps its name)
        const auto next = genpresets::withPreset (*now, spare);
        if (! next)
            return;
        at->second = { now->name, now->instrument, genpresets::soundOf (*now) };
        engine.editSong ([ch = channel, kind = now->instrument, c = *next] (Song& s) {
            if (ch < (int) s.channels.size() && s.channels[(std::size_t) ch].instrument == kind)
                s.channels[(std::size_t) ch] = c;
        });
    }

    static std::map<int, genpresets::Preset>& spareSounds()
    {
        static std::map<int, genpresets::Preset> sounds; // (channel index -> the stored sound)
        return sounds;
    }

    // "Save preset...": the name box, then the file; the box shows the new preset (the channel keeps its name)
    void saveAs()
    {
        const auto* d = def();
        if (d == nullptr)
            return;
        genpresetui::askName (*this, current >= 0 ? currentName : lynx::utf8text::toJuce (d->name),
                              [safe = juce::Component::SafePointer<ChannelPresetBar> (this)] (const juce::String& name) {
                                  if (safe != nullptr)
                                      safe->saveNamed (name);
                              });
    }

    bool saveNamed (const juce::String& name)
    {
        if (auto& bar = lead(); &bar != this)
            return bar.saveNamed (name);
        const auto* d = def();
        if (d == nullptr)
            return false;
        juce::File written;
        juce::String error;
        if (! genpresetui::save (*d, name, written, error))
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Save preset"), error);
            return false;
        }
        relist (written.getFullPathName());
        return true;
    }

    juce::String shownName()
    {
        auto& bar = lead();
        (void) bar.list();
        return bar.current >= 0 ? bar.currentName : juce::String();
    }
    int presetCount() { return (int) lead().list().size(); }
    int userPresetCount()
    {
        auto& bar = lead();
        return (int) bar.list().size() - bar.userFrom;
    }
    bool loadAt (int index) { return lead().load (index, false); }

private:
    // the user's presets as they are on disk now, the rest of the list kept; the current preset stays selected
    void refreshUserPresets()
    {
        const auto* d = def();
        if (! loaded || d == nullptr || d->instrument != listedKind)
            return;
        const auto was = current >= userFrom && current < (int) presets.size() ? presets[(std::size_t) current].path : std::string();
        presets.resize ((std::size_t) userFrom);
        for (const auto& f : genpresetui::userPresets (listedKind))
            presets.push_back ({ f.getFullPathName().toStdString(), {}, f.getFileNameWithoutExtension().toStdString() });
        if (! was.empty())
        {
            current = -1;
            for (int i = userFrom; i < (int) presets.size(); ++i)
                if (presets[(std::size_t) i].path == was)
                    current = i;
            if (current < 0)
                currentName = {};
        }
    }

    // the list again (a preset was saved or deleted); `select` (a file path) becomes the current preset
    void relist (const juce::String& select)
    {
        loaded = false;
        const auto& all = list();
        current = -1;
        currentName = {};
        for (int i = userFrom; i < (int) all.size() && select.isNotEmpty(); ++i)
            if (juce::File (lynx::utf8text::toJuce (all[(std::size_t) i].path)) == juce::File (select))
            {
                current = i;
                currentName = lynx::utf8text::toJuce (all[(std::size_t) i].name);
            }
        repaint();
    }

    AudioEngine& engine;
    int channel;
    const bool follower;
    juce::TextButton prev { juce::String::fromUTF8 ("\xe2\x97\x80") }, next { juce::String::fromUTF8 ("\xe2\x96\xb6") };
    juce::Rectangle<int> nameArea, prevArea, nextArea;
    bool titleLook = false;
    bool armed = true; // (round 190mc: the press did not just bring the window to the front)
    int pressedPart = 0;
    std::vector<presetcycle::Preset> presets;
    InstrumentKind listedKind = InstrumentKind::synth;
    bool loaded = false;
    int current = -1;
    int userFrom = 0; // the first of the user's own presets in `presets`
    juce::String currentName;
};

// FL's ON switch of a channel (round 190in, design190ia FW-2): a round green LED (15 px) with its caption under it, as
// FL's wrapper draws it; off = a dark LED. Clicking it mutes / unmutes the channel.
class OnLed final : public juce::Button
{
public:
    OnLed() : juce::Button (tr ("On"))
    {
        setClickingTogglesState (true);
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        using namespace theme;
        const auto b = getLocalBounds().toFloat();
        const auto led = juce::Rectangle<float> (15.0f, 15.0f).withCentre ({ b.getCentreX(), 18.0f });
        if (getToggleState())
        {
            g.setGradientFill (juce::ColourGradient (colour::ledOn.brighter (0.3f), led.getCentreX() - 2.0f, led.getCentreY() - 2.0f,
                                                     juce::Colour (0xff2a9d5e), led.getRight(), led.getBottom(), true));
            g.fillEllipse (led);
            g.setColour (over ? colour::textSecondary : juce::Colour (0xff1e5e3a));
        }
        else
        {
            g.setColour (juce::Colour (0xff2a2d34));
            g.fillEllipse (led);
            g.setColour (over ? colour::textSecondary : colour::borderStrong);
        }
        g.drawEllipse (led.reduced (0.5f), 1.0f);
        g.setColour (over || down ? colour::textPrimary : colour::textSecondary);
        // (round 190zg: pt-BR "LIGADO" takes a smaller size rather than "LIGA…": FrameKnob::fittedFont)
        const auto text = caps (getButtonText());
        g.setFont (FrameKnob::fittedFont (font (type::caption, true), text, (float) getWidth()));
        lynx::textcache::drawFittedText (g, text, juce::Rectangle<int> (0, (int) FrameKnob::headerCaptionTop, getWidth(), 10), juce::Justification::centred, 1, 1.0f);
    }
};

// FL's channel controls at the right of a channel's window header (ON, PAN, VOL, PITCH, RANGE, TRACK; REA round 143b,
// round 190in's FL look, design190ia FW-2..FW-4): the channel window's header and a hosted instrument's wrapper header
// (FW-7) show the same strip. Its width is `preferredWidth`; the controls keep FL's places from its right edge.
class ChannelHeaderControls final : public juce::Component,
                                    private juce::ChangeListener
{
public:
    static constexpr int preferredWidth = 232;

    ChannelHeaderControls (AudioEngine& e, int c) : engine (e), channel (c)
    {
        on.setTooltip (tr ("Channel on / off (mute)"));
        on.onClick = [this] {
            const auto muted = ! on.getToggleState();
            engine.editSong ([ch = channel, muted] (Song& s) {
                if (ch < (int) s.channels.size())
                    s.channels[(std::size_t) ch].muted = muted;
            });
        };
        addAndMakeVisible (on);
        const auto name = [this] { return channelNameOf (engine.getSong(), channel); };
        auto headerKnob = [this] (std::function<ui::ValueSpec()> spec, std::function<double (const ChannelDef&)> get, std::function<void (Song&, int, double)> set,
                                  const char* caption) {
            auto k = std::make_unique<FrameKnob> (
                engine, std::move (spec),
                [this, get] { return channel < (int) engine.getSong().channels.size() ? get (engine.getSong().channels[(std::size_t) channel]) : 0.0; },
                [this, set] (double v) {
                    engine.editSong ([ch = channel, set, v] (Song& s) {
                        if (ch < (int) s.channels.size())
                            set (s, ch, v);
                    });
                },
                caption[0] == '@' ? trc (caption) : tr (caption)); // (round 190zg: a short form of its own, "@context: text")
            addAndMakeVisible (*k);
            header.push_back (std::move (k));
        };
        headerKnob ([this, name] {
                        auto s = ui::panSpec (name() + " - " + tr ("Pan"));
                        s.target = AutomationTarget { AutomationTargetKind::channelPan, channel };
                        return s;
                    },
                    [] (const ChannelDef& d) { return (double) d.pan; }, [] (Song& s, int ch, double v) { s.channels[(std::size_t) ch].pan = (float) v; },
                    TR_NOOP ("@channel header: Pan")); // (round 190zg: pl "PANORAMA" was cut in FL's column at 7 px)
        headerKnob ([this, name] {
                        auto s = ui::percentSpec (name() + " - " + tr ("Volume"), 0.78);
                        s.target = AutomationTarget { AutomationTargetKind::channelVolume, channel };
                        return s;
                    },
                    [] (const ChannelDef& d) { return (double) d.volume; },
                    [] (Song& s, int ch, double v) { s.channels[(std::size_t) ch].volume = (float) v; }, TR_NOOP ("Vol"));
        // FL's PITCH knob and its RANGE (REA round 146b): the channel's pitch, within ± range semitones
        headerKnob ([this, name] {
                        ui::ValueSpec s;
                        s.name = name() + " - " + tr ("Pitch (semitones, within the range)");
                        const auto range = channel < (int) engine.getSong().channels.size() ? engine.getSong().channels[(std::size_t) channel].misc.pitchRange : 2;
                        s.minimum = -juce::jmax (1, range);
                        s.maximum = juce::jmax (1, range);
                        s.toText = [] (double v) { return tr ("{0} cents", { juce::String (juce::roundToInt (v * 100.0)) }); };
                        // round 190ti (Discord 11-30): FL's PITCH knob is automatable (its menu's Create automation clip, live
                        // check 11-30 on a Slicex channel): FL's channel parameter 4 (round 190py's target)
                        if (channel >= 0)
                            s.target = AutomationTarget { AutomationTargetKind::channelParam, channel, 0, channelPitchParam };
                        return s;
                    },
                    [] (const ChannelDef& d) { return (double) d.sampler.pitch; },
                    [] (Song& s, int ch, double v) { s.channels[(std::size_t) ch].sampler.pitch = (float) juce::jlimit (-24.0, 24.0, v); }, TR_NOOP ("Pitch"));
        headerKnob ([name] { return ui::digitWheel (countSpec (name() + " - " + tr ("Pitch knob range (semitones)"), 48, 2,
                                                              [] (int v) { return juce::String (v); })); },
                    [] (const ChannelDef& d) { return (double) d.misc.pitchRange; },
                    [] (Song& s, int ch, double v) { s.channels[(std::size_t) ch].misc.pitchRange = juce::jlimit (0, 48, juce::roundToInt (v)); },
                    TR_NOOP ("Range"));
        header.back()->digitBox = true;
        // FL's TRACK digiwheel (round 168s, issue #32 "very small and not accurate"): a wheel notch or 8 px of drag = the
        // next insert (round 190tv), double-click shows the insert in the Mixer, the menu has "Assign to free mixer track"
        headerKnob ([this, name] {
                        auto spec = ui::digitWheel (countSpec (name() + " - " + tr ("Target mixer track"), maxMixerTracks - 1, 0,
                                                          [this] (int t) {
                                                              if (t == 0)
                                                                  return tr ("Master");
                                                              // round 190rs (G-04): the insert's own name after its number
                                                              const auto& mixer = engine.getSong().mixer;
                                                              const auto own = t < (int) mixer.size() ? juce::String (juce::CharPointer_UTF8 (mixer[(std::size_t) t].name.c_str())).trim()
                                                                                                      : juce::String();
                                                              return own.isEmpty() || own == "Insert " + juce::String (t) ? juce::String (t)
                                                                                                                          : juce::String (t) + " · " + own;
                                                          }));
                        spec.flWheelStop = (double) mixerops::lastInsert (engine.getSong()); // (round 190tv: Alt+wheel's stop)
                        return spec;
                    },
                    [] (const ChannelDef& d) { return (double) d.mixerTrack; },
                    [] (Song& s, int ch, double v) {
                        mixerops::routeChannel (s, ch, juce::roundToInt (v)); // any insert (round 162): missing ones are added
                    },
                    TR_NOOP ("Track"));
        {
            auto& track = *header.back();
            track.digitBox = true;
            // issue #466 (round 190wm): the box shows the number only, as FL's TRACK box (round 190rs G-04 meant the
            // insert's name for the hint bar, where it stays)
            // round 190zg: routed to the Master, FL's box shows "---" (FL 2026 capture: "808 Kick (Master)"); the hint
            // bar and the title still name the Master
            track.boxText = [] (double v) {
                const auto t = juce::roundToInt (v);
                return t == 0 ? juce::String ("---") : juce::String (t);
            };
            track.doubleClicked = [this] {
                if (channel < (int) engine.getSong().channels.size() && openMixerInsertHandler())
                    openMixerInsertHandler() (engine.getSong().channels[(std::size_t) channel].mixerTrack);
            };
            track.extraMenuItems = [this] (juce::PopupMenu& menu) {
                menu.addItem (tr ("Assign to free mixer track"), [this] {
                    engine.editSong ([ch = channel] (Song& s) {
                        if (ch < (int) s.channels.size())
                            s.channels[(std::size_t) ch].mixerTrack = s.claimFreeInsert();
                    });
                });
            };
        }

        for (auto& k : header)
            k->headerLook = true;
        header[1]->restArc = theme::colour::ledOn; // FL's green VOL ring
        header[3]->joinLeft = true;                // RANGE, attached to the PITCH knob
        refresh();
        engine.addChangeListener (this);
    }

    ~ChannelHeaderControls() override { engine.removeChangeListener (this); }

    void resized() override
    {
        // FL's places from the right edge (ref/fl-plugin-wrapper-flex.png: ON 214, PAN 180, VOL 145, PITCH 111 px to the
        // centre; RANGE right of PITCH; TRACK 7 px in)
        const auto w = getWidth(), h = getHeight();
        on.setBounds (w - 229, 0, 30, h);
        // (round 190oj WG-1: RANGE at w-92, not w-96 — the PITCH and RANGE columns overlapped by 2 px and their captions
        // ran together, "PITCHRANGE"; de "TONHÖHE" / "BEREICH" drew over each other)
        // (round 190wt: RANGE's column 40 wide, up to TRACK, for its caption; the badge stays 28)
        const int xs[] = { w - 197, w - 162, w - 128, w - 92, w - 52 };
        const int ws[] = { 34, 34, 34, 40, 46 };
        for (std::size_t i = 0; i < header.size() && i < 5; ++i)
            header[i]->setBounds (xs[i], 0, ws[i], h);
    }

private:
    void refresh()
    {
        if (channel < (int) engine.getSong().channels.size())
            on.setToggleState (! engine.getSong().channels[(std::size_t) channel].muted, juce::dontSendNotification);
        for (auto& k : header)
            k->repaint();
    }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }

    AudioEngine& engine;
    int channel;
    OnLed on;
    std::vector<std::unique_ptr<FrameKnob>> header;
};

// Issue #321 (round 190rv): FL's ON and MIX LEVEL at the right end of an effect's wrapper strip (FL 2026, an effect
// window's "Detailed settings": raw/fl9onc.png of round 190rv; ON = the mixer slot's LED, "Mute / solo"; MIX LEVEL = the
// slot's mix knob, "Mix level: 100%"). The same edits as the Mixer slot's LED (pluginheader::clickLed) and mix knob.
class EffectHeaderControls final : public juce::Component,
                                   private juce::ChangeListener
{
public:
    static constexpr int preferredWidth = 82;

    EffectHeaderControls (AudioEngine& e, int t, int sl) : engine (e), track (t), slot (sl)
    {
        on.setTooltip (pluginheader::ledHint());
        on.setClickingTogglesState (false);
        on.onClick = [this] {
            if (fx() != nullptr)
                pluginheader::clickLed (engine, track, slot, juce::ModifierKeys::currentModifiers);
        };
        addAndMakeVisible (on);
        mix = std::make_unique<FrameKnob> (
            engine,
            [this] {
                const auto& song = engine.getSong();
                const auto* f = fx();
                const auto insert = track < (int) song.mixer.size() ? lynx::utf8text::toJuce (song.mixer[(std::size_t) track].name) : juce::String();
                auto spec = ui::percentSpec (insert + " - " + (f != nullptr ? lynx::utf8text::toJuce (effectInfo (f->kind).name) : juce::String()) + " - "
                                                 + tr ("Mix level"),
                                             1.0);
                spec.target = AutomationTarget { AutomationTargetKind::effectMix, track, slot };
                return spec;
            },
            [this] { const auto* f = fx(); return f != nullptr ? (double) f->mix : 1.0; },
            [this] (double v) {
                engine.editSong ([t = track, sl = slot, v] (Song& s) {
                    if (t < (int) s.mixer.size() && sl < (int) s.mixer[(std::size_t) t].effects.size())
                        s.mixer[(std::size_t) t].effects[(std::size_t) sl].mix = (float) juce::jlimit (0.0, 1.0, v);
                });
            },
            tr ("Mix level"));
        mix->headerLook = true;
        // FL's orange MIX LEVEL ring (raw/fl9on.png: 255, 168, 48). Issue #574 (round 193b2): only in a theme that copies FL's;
        // else the Mixer slot's color for the same knob, gray too while the effect is off
        mix->restArcNow = [this] {
            const auto* f = fx();
            return theme::colour::flMixLevel ? juce::Colour (0xffffa830) : f == nullptr || f->enabled ? theme::colour::info : theme::colour::textDisabled;
        };
        addAndMakeVisible (*mix);
        refresh();
        engine.addChangeListener (this);
    }

    ~EffectHeaderControls() override { engine.removeChangeListener (this); }

    void resized() override
    {
        // FL's places from the right edge (round 190rv raw/fl9onc.png: ON's LED 65 px, MIX LEVEL's knob 30 px to the centre)
        const auto w = getWidth(), h = getHeight();
        on.setBounds (w - 80, 0, 30, h);
        mix->setBounds (w - 50, 0, 40, h);
    }

private:
    const EffectSlot* fx() const
    {
        const auto& m = engine.getSong().mixer;
        if (track < 0 || track >= (int) m.size() || slot < 0 || slot >= (int) m[(std::size_t) track].effects.size())
            return nullptr;
        return &m[(std::size_t) track].effects[(std::size_t) slot];
    }
    void refresh()
    {
        const auto* f = fx();
        on.setToggleState (f != nullptr && f->enabled, juce::dontSendNotification);
        mix->repaint();
    }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }

    AudioEngine& engine;
    int track, slot;
    OnLed on;
    std::unique_ptr<FrameKnob> mix;
};

// The frame: header strip (tabs on the left; ON, PAN, VOL, TRACK on the right) over the page of the selected tab.
// Round 190in (design190ia FW-1, FW-5): FL's 46 px strip — the tabs are FL's 44 px icon tabs flush at the left (the
// shown one raised, its icon green), the preset ◀ name ▶ and FL's ▸ menu go to the window's title bar when the window
// has LYNX's own (docked), else they sit in the strip (▸ at the far left, the presets after the tabs).
class ChannelFrame final : public juce::Component
{
public:
    static constexpr int headerHeight = 46;

    // c.index < 0 (a Patcher node, round 164f): the instrument's pages alone, without the channel's header and Misc tab
    ChannelFrame (AudioEngine& e, ChannelRef c, std::unique_ptr<juce::Component> instrumentPage, std::unique_ptr<juce::Component> envelopePage)
        : engine (e), channel (c.index), node (c.index < 0)
    {
        auto addPage = [this] (std::unique_ptr<juce::Component> page, const juce::String& title, const juce::String& tip, Icon icon) {
            // FL's icon tab (FW-1): the caption is the tooltip and the hint
            auto button = std::make_unique<IconButton> (title, icon);
            // (the hint bar shows the tooltip too: ui/HintBar.h rule 3). Round 191aa: a hint that starts with the tab's
            // name (FL's "Sample settings", "Miscellaneous functions: ...") is not repeated after it
            button->setTooltip (tip == title || tip.startsWith (title + ":") ? tip : title + ": " + tip);
            // round 190yv (K-icons 77f6ae): FL-exact icon tabs; screen readers get the tab's name and its explanation
            button->setTitle (title);
            button->setDescription (tip);
            button->setFlat (true);
            button->setCorners (false, false);
            button->setOnColour (theme::colour::bg5);
            button->setIconColourWhenOn (theme::colour::ledOn);
            button->setIconColour (theme::colour::textSecondary);
            button->setIconSizing (0.5f, 22.0f);
            button->setWantsKeyboardFocus (false);
            button->setClickingTogglesState (true);
            button->setRadioGroupId (1);
            const auto index = (int) pages.size();
            button->onClick = [this, index] { showTab (index); };
            addAndMakeVisible (*button);
            addChildComponent (*page);
            sizes.push_back ({ juce::jmax (1, page->getWidth()), juce::jmax (1, page->getHeight()) });
            tabs.push_back (std::move (button));
            pages.push_back (std::move (page));
        };
        instrumentPageFirst = instrumentPage != nullptr;
        if (instrumentPage != nullptr) // (none: a channel whose instrument has its own window, e.g. a hosted plugin)
        {
            // FL's channel window has one "Sample settings" sheet for the Sampler and for an audio clip's channel, and a
            // "Plugin editor" sheet for every other generator (TPluginForm BtnHint "|Sample settings" / "|Plugin editor").
            // Round 191aa: the tabs take FL's names (FL 2026's hints on a Sampler: "Sample settings", "Envelope /
            // instrument settings", "Miscellaneous functions", misc035_191aa/gui/raw h1-h3; LYNX had "Sample", "Plugin",
            // "Envelope / instrument" and "Misc")
            const auto kind = channel >= 0 && channel < (int) engine.getSong().channels.size()
                                  ? engine.getSong().channels[(std::size_t) channel].instrument
                                  : InstrumentKind::synth;
            // FL 2026's Sampler window keeps one size on all its tabs (Sample, Envelope / instrument, Misc; checked in
            // FL, round 190pw); every other channel window takes the shown tab's size (FL, PR #259). Round 190qd.
            oneSize = kind == InstrumentKind::sampler;
            if (kind == InstrumentKind::sampler || kind == InstrumentKind::audioClip)
                addPage (std::move (instrumentPage), tr ("Sample settings"), tr ("Sample settings"), Icon::audioFile);
            else
            {
                // round 190in (FW-6): the engine's description ("Harmless — FL's additive engine…") is the tab's tooltip
                auto tip = tr ("The instrument's own settings");
                if (auto* model = dynamic_cast<ModelPanel*> (instrumentPage.get()))
                    tip = model->description();
                addPage (std::move (instrumentPage), tr ("Plugin editor"), tip, Icon::pluginPicker);
            }
        }
        // round 190rt (issue #311): a plugin generator's page of FL's plugin voice processor is FL 2026's "Plugin options"
        // tab (3x Osc, DX10, Fruity Slicer: the tab's hint, live check 190rt); the Sampler / Synth keep LYNX's page name
        const auto pluginVoice = [&] {
            const auto* d = channel >= 0 && channel < (int) engine.getSong().channels.size() ? &engine.getSong().channels[(std::size_t) channel] : nullptr;
            return d != nullptr && (d->instrument == InstrumentKind::fruityslicer || flvoiceblock::has (*d));
        }();
        if (envelopePage != nullptr)
            addPage (std::move (envelopePage), pluginVoice ? tr ("Plugin options") : tr ("Envelope / instrument settings"),
                     pluginVoice ? tr ("The voice's envelopes and LFOs (Panning, Volume, Mod X, Mod Y, Pitch) and its filter")
                                 : tr ("Envelope / instrument settings: the filter and pitch envelopes and the LFOs"),
                     Icon::envelope);
        // round 190xs (owner decision, 0.1.35): Braid's modulation matrix (Live's Meld matrix) on a tab of its own, after
        // the instrument's pages (Braid has no Envelope / instrument page: Plugin, Modulation matrix, Misc; Misc stays last)
        if (const auto* d = c.get (e); d != nullptr && d->instrument == InstrumentKind::braid && instrumentPageFirst)
            addPage (makeBraidMatrixPage (e, c.locate, c.index), tr ("Modulation matrix"),
                     tr ("Which envelope, LFO or MIDI source moves which of Braid's knobs, and how much"), Icon::graph);
        if (node)
        {
            showTab (0); // sizes itself to tab 0's own recorded size
            return;
        }
        addPage (std::make_unique<MiscPanel> (engine, channel), tr ("Miscellaneous functions"), tr ("Miscellaneous functions: levels, polyphony, time, tracking, cut groups, arpeggiator, echo delay"),
                 Icon::wrench);

        controls = std::make_unique<ChannelHeaderControls> (engine, channel);
        addAndMakeVisible (*controls);
        // FL's ▸ wrapper menu (round 190in, R8): in the strip until the window takes it into its title bar
        addAndMakeVisible (menuArrow);
        menuArrow.onClick = [this] { showWrapperMenu (menuArrow); };
        if (ChannelPresetBar::wanted (engine, channel))
        {
            presetBar = std::make_unique<ChannelPresetBar> (engine, channel);
            presetBar->onLoaded = [this, hasPage = instrumentPageFirst] (const juce::String& oldName, const juce::String& newName) {
                // the plugin page shows the new preset's settings, the window takes the channel's new name (as FL)
                juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<ChannelFrame> (this), hasPage, oldName, newName] {
                    if (safe != nullptr)
                        safe->presetLoaded (hasPage, oldName, newName);
                });
            };
            addAndMakeVisible (*presetBar);
            if (! pages.empty())
                (void) helixcards::frameChanged (*pages.front()); // (round 192c: one preset box, this one)
        }
        showTab (0); // sizes itself to tab 0's own recorded size
    }

    void showTab (int index)
    {
        index = juce::jlimit (0, (int) pages.size() - 1, index);
        current = index;
        for (int i = 0; i < (int) pages.size(); ++i)
        {
            pages[(std::size_t) i]->setVisible (i == index);
            tabs[(std::size_t) i]->setToggleState (i == index, juce::dontSendNotification);
        }
        const auto size = desiredSize();
        if (size.x != getWidth() || size.y != getHeight())
            setSize (size.x, size.y);
        else
            resized();
    }

    bool isHeaderCollapsed() const noexcept { return headerCollapsed;}

    void setHeaderCollapsed (bool collapsed)
    {
        if (headerCollapsed == collapsed)
            return;
        headerCollapsed = collapsed;
        for (auto& t : tabs)
            t->setVisible (! headerCollapsed);
        if (controls != nullptr)
            controls->setVisible (! headerCollapsed);
        const auto size = desiredSize();
        if (size.x != getWidth() || size.y != getHeight())
            setSize (size.x, size.y);
        else
            resized();
        repaint();
    }

    void presetLoaded (bool hasPage, const juce::String& oldName, const juce::String& newName)
    {
        // (round 192c: Helix's page follows its channel by itself, and stays on the page the presets are compared on)
        if (hasPage && ! pages.empty() && ! helixcards::presetLoaded (*pages.front()))
            if (auto fresh = makeChannelSettingsPanel (engine, channel))
            {
                removeChildComponent (pages.front().get());
                pages.front() = std::move (fresh);
                addChildComponent (*pages.front());
                resized();
                showTab (current);
            }
        if (auto* window = findParentComponentOfClass<juce::DocumentWindow>())
            if (const auto title = window->getName(); oldName.isNotEmpty() && title.startsWith (oldName))
                window->setName (newName + title.substring (oldName.length()));
    }

    int getTab() const noexcept { return current; }
    int tabCount() const noexcept { return (int) pages.size(); }
    // round 191aa (checks): each tab's name and hint, in order
    std::vector<std::pair<juce::String, juce::String>> tabNames() const
    {
        std::vector<std::pair<juce::String, juce::String>> names;
        for (const auto& t : tabs)
            names.push_back ({ t->getTitle(), t->getTooltip() });
        return names;
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg2);
        const auto hh = currentHeaderHeight();
        if (hh > 0)
        {
            g.setColour (theme::colour::bg3);
            g.fillRect (getLocalBounds().removeFromTop (hh));
            g.setColour (theme::colour::border);
            g.drawHorizontalLine (hh - 1, 0.0f, (float) getWidth());
            for (auto& t : tabs) // FL's tabs sit side by side; a 1 px line closes each
                g.fillRect (t->getRight(), 0, 1, hh - 1);
        }
    }

    // Round 190in: the window's title bar shows the ▸ menu and the presets (docked: LYNX's own title bar); the strip
    // gives them up. The window calls this once it knows.
    void movePresetsToTitleBar (juce::Component& titleBarOwner)
    {
        presetsInTitle = true;
        menuArrow.setVisible (false);
        if (presetBar != nullptr)
        {
            presetBar->setTitleLook (true);
            titleBarOwner.addAndMakeVisible (*presetBar);
            if (! pages.empty())
                (void) helixcards::frameChanged (*pages.front()); // (round 192c: Helix's page has the box now)
        }
        resized();
    }
    juce::Component* presetComponent() const noexcept { return presetBar.get(); }
    ChannelPresetBar* presets() const noexcept { return presetBar.get(); }
    int channelIndex() const noexcept { return channel; }

    // FL's ▸ wrapper menu of this channel (round 190in, details190if R8). `scaling` / `detached`: the window's items.
    std::function<void (wrappermenu::Spec&)> windowItems;
    void showWrapperMenu (juce::Component& anchor);
    juce::PopupMenu buildWrapperMenu();

    void resized() override
    {
        const auto hh = currentHeaderHeight();
        if (hh > 0)
        {
            auto strip = getLocalBounds().removeFromTop (hh - 1);
            if (menuArrow.isVisible())
                menuArrow.setBounds (strip.removeFromLeft (20).withSizeKeepingCentre (20, 24));
            for (auto& t : tabs) // FL's 44 px icon tabs, side by side, the strip's whole height
            {
                t->setBounds (strip.removeFromLeft (44));
                strip.removeFromLeft (1);
            }
            if (controls != nullptr)
                controls->setBounds (getWidth() - ChannelHeaderControls::preferredWidth, 0, ChannelHeaderControls::preferredWidth, hh - 1);
            if (presetBar != nullptr && ! presetsInTitle) // one row after the tabs (FW-5: where there is no title bar of LYNX's)
            {
                strip.removeFromLeft (8);
                const auto room = (controls != nullptr ? controls->getX() : getWidth()) - 8 - strip.getX();
                presetBar->setBounds (strip.withWidth (juce::jlimit (0, 280, room)).withSizeKeepingCentre (juce::jlimit (0, 280, room), 22));
            }
        }
        // each page keeps its own size (some scale their drawing with it), centred under the header
        // when hh(current header height) is 0 the body just starts at the top, so the plugin's own size never changes
        const auto body = getLocalBounds().withTrimmedTop (hh);
        const juce::ScopedValueSetter<bool> placing (laying, true);
        for (std::size_t i = 0; i < pages.size(); ++i)
        {
            // the Sampler's window keeps one size on all tabs: its Envelope and Misc pages take the Sample page's height
            const auto fill = oneSize && ! (instrumentPageFirst && i == 0);
            const auto w = juce::jmin (body.getWidth(), sizes[i].x), h = fill ? body.getHeight() : juce::jmin (body.getHeight(), sizes[i].y);
            pages[i]->setBounds (body.getX() + (body.getWidth() - w) / 2, body.getY(), w, h);
        }
    }

    // A page that sizes itself (Slicex's display modes and keyboard button, round 190hg): the frame takes the new
    // size and its window follows, as FL's plugin window does. Sizes set by resized() itself are not news.
    void childBoundsChanged (juce::Component* child) override
    {
        if (laying)
            return;
        for (std::size_t i = 0; i < pages.size(); ++i)
            if (pages[i].get() == child)
            {
                const juce::Point<int> now { juce::jmax (1, child->getWidth()), juce::jmax (1, child->getHeight()) };
                if (now == sizes[i])
                    return;
                sizes[i] = now;
                if ((int) i !=  current && ! oneSize) // a hidden tab resized itself; apply it only once that tab is shown again
                    return;
                const auto size = desiredSize();
                if (size.x != getWidth() || size.y != getHeight())
                    setSize (size.x, size.y);
                else
                    resized();
                return;
            }
    }

private:
    int currentHeaderHeight() const noexcept { return headerCollapsed ? 0 : headerHeight; }

    // The window's size comes only from the tab now showing — not the largest tab, as it used to (issue: switching
    // to a smaller tab never shrank the window). showTab() and childBoundsChanged() both resize through this.
    juce::Point<int> desiredSize() const
    {
        if (oneSize) // the Sampler (FL): one size on every tab, the largest page's; smaller pages sit centred under the strip
        {
            int width = 1, height = 1;
            for (const auto& size : sizes)
            {
                width = juce::jmax (width, size.x);
                height = juce::jmax (height, size.y);
            }
            return { width, currentHeaderHeight() + height };
        }
        if (current < 0 || current >= (int) sizes.size())
            return { 1, currentHeaderHeight() + 1 };
        const auto& size = sizes[(std::size_t) current];
        return { juce::jmax (1, size.x), currentHeaderHeight() + juce::jmax (1, size.y) };
    }

    AudioEngine& engine;
    int channel;
    bool node = false;
    bool oneSize = false; // the Sampler's window: one size across its tabs (FL), see desiredSize()
    bool headerCollapsed = false; // set only by SettingsWindow, only when docked (its gear); see setHeaderCollapsed()
    int current = 0;
    std::vector<std::unique_ptr<IconButton>> tabs;
    std::vector<std::unique_ptr<juce::Component>> pages;
    std::vector<juce::Point<int>> sizes;
    bool laying = false; // (resized() is placing the pages)
    std::unique_ptr<ChannelHeaderControls> controls;
    wrappermenu::MenuArrow menuArrow;
    std::unique_ptr<ChannelPresetBar> presetBar;
    bool instrumentPageFirst = false, presetsInTitle = false;
};

void ChannelFrame::showWrapperMenu (juce::Component& anchor)
{
    buildWrapperMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&anchor));
}

ChannelPresetBar& ChannelPresetBar::lead()
{
    if (follower)
        if (auto* frame = findParentComponentOfClass<ChannelFrame>())
            if (auto* bar = frame->presets(); bar != nullptr && bar != this)
                return *bar;
    return *this;
}

juce::PopupMenu ChannelFrame::buildWrapperMenu()
{
    // FL's channel ▸ menu (FL manual, Channel Settings › Menu commands; Plugin wrapper › Plugin Menu; capture
    // live190gu/genpreset/fl-wrapper-menu-slicex.png). The Channel rack's own items come from the main window.
    wrappermenu::Spec spec;
    spec.channel = true;
    if (channelWrapperItemsHandler())
        channelWrapperItemsHandler() (channel, spec);
    if (auto* bar = presetBar.get())
    {
        const juce::Component::SafePointer<ChannelPresetBar> safe (bar);
        spec.presets = [safe] (juce::PopupMenu& m) {
            if (safe != nullptr)
                m = safe->buildMenu();
        };
        spec.savePresetAs = [safe] {
            if (safe != nullptr)
                safe->saveAs();
        };
    }
    if (const auto* d = channel >= 0 && channel < (int) engine.getSong().channels.size() ? &engine.getSong().channels[(std::size_t) channel] : nullptr;
        d != nullptr && genpresets::canSave (d->instrument) && locateInBrowserHandler())
        spec.browsePresets = [folder = genpresetui::folderFor (d->instrument)] {
            folder.createDirectory();
            if (locateInBrowserHandler())
                locateInBrowserHandler() (folder);
        };
    // round 190oa (DF-131): FL's Help opens the plugin's manual page; LYNX opens its wiki page (a sample channel: the
    // Channel rack's page, as FL's channel settings help)
    if (const auto* d = channel >= 0 && channel < (int) engine.getSong().channels.size() ? &engine.getSong().channels[(std::size_t) channel] : nullptr;
        d != nullptr && d->instrument != InstrumentKind::plugin)
    {
        const auto sampleChannel = d->instrument == InstrumentKind::sampler || d->instrument == InstrumentKind::audioClip;
        if (sampleChannel)
        {
            // capture 190oa B4 (an Audio clip channel): no Help; the Channel column ends with Sample ▸ = the waveform's
            // menu (Reload, Save as..., Locate file, the clipboard, the editors, Open in new ... channel, Detect tempo,
            // Get properties, the two views)
            spec.showHelp = false;
            for (auto& page : pages)
                if (auto* panel = dynamic_cast<SettingsPanel*> (page.get()))
                {
                    const juce::Component::SafePointer<SettingsPanel> safe (panel);
                    spec.sample = [safe] (juce::PopupMenu& m) {
                        if (safe != nullptr)
                            m = safe->waveMenuForShot();
                    };
                    break;
                }
        }
        else
            spec.help = [url = pluginhelp::pageFor (genpresets::engineName (d->instrument), true)] {
                lynx::openWebLink (lynx::utf8text::toJuce (url));
            };
    }
    // round 190ti: Slicex's Parameters section as FL's (live check 11-30, its wrapper menu): Link all parameters... and
    // Browse parameters, on its masters (slicex::automationParams)
    if (const auto* d = channel >= 0 && channel < (int) engine.getSong().channels.size() ? &engine.getSong().channels[(std::size_t) channel] : nullptr;
        d != nullptr && d->instrument == InstrumentKind::slicex)
    {
        std::vector<AutomationTarget> targets;
        for (const auto& p : slicex::automationParams())
            targets.push_back ({ AutomationTargetKind::channelParam, channel, 0, p.index });
        spec.linkAll = [this, targets] { openRemoteControlSettings (engine, targets, false); };
        if (wrappermenu::browseParametersHandler())
            spec.browseParameters = [ch = channel] {
                if (wrappermenu::browseParametersHandler())
                    wrappermenu::browseParametersHandler() (false, ch, 0);
            };
    }
    {
        auto last = automateLastTweakedItem (engine, { AutomationTargetKind::channelParam, channel, 0, 0 });
        spec.automateLastText = last.text;
        spec.automateLast = std::move (last.action);
    }
    // FL's Route to free mixer track (Ctrl+L): the channel to the first free insert
    spec.routeToFreeMixerTrack = [this] {
        engine.editSong ([ch = channel] (Song& s) {
            if (ch >= 0 && ch < (int) s.channels.size())
                s.channels[(std::size_t) ch].mixerTrack = s.claimFreeInsert();
        });
    };
    if (windowItems)
        windowItems (spec);
    // round 190rh: the engine's data set (core/NativeData.h): FL's, when its file is on this computer, or LYNX's own
    if (const auto* d = channel >= 0 && channel < (int) engine.getSong().channels.size() ? &engine.getSong().channels[(std::size_t) channel] : nullptr;
        d != nullptr && nativedata::hasOwnSet (d->instrument) && natives::dataSource (*d) != natives::DataSource::notNeeded)
    {
        const auto own = nativedata::isOwn (d->samplePath);
        const auto path = own ? natives::flDataPath (d->instrument, flStudioAccess()) : nativedata::ownPath (d->instrument);
        const juce::Component::SafePointer<ChannelFrame> safe (this);
        const auto kind = d->instrument;
        spec.extra = [safe, own, path, kind, next = spec.extra] (juce::PopupMenu& m) {
            if (next)
                next (m);
            m.addItem (own ? tr ("Use FL Studio's data") : tr ("Use LYNX SHARE's own data"), ! path.empty(), false, [safe, path, kind] {
                if (safe != nullptr)
                    safe->engine.editSong ([ch = safe->channel, path, kind] (Song& s) {
                        if (ch >= 0 && ch < (int) s.channels.size() && s.channels[(std::size_t) ch].instrument == kind)
                            s.channels[(std::size_t) ch].samplePath = path;
                    });
            });
        };
    }
    return wrappermenu::build (spec);
}

bool hasEnvelopeTab (InstrumentKind kind) noexcept
{
    return kind == InstrumentKind::synth || kind == InstrumentKind::sampler;
}

// Round 191v: FL 2026's Sampler page "Envelope / instrument": FL's voice page (the target tabs, Envelope, LFO, Filter)
// and under it the Root note section, which FL shows here as well as on Misc (FL's shot:
// env035_191v/shots/fl-sampler-envelope-vol.png). The window keeps the Sample page's size, as FL's does.
class SamplerEnvelopePage final : public juce::Component
{
public:
    SamplerEnvelopePage (std::unique_ptr<juce::Component> voicePage, std::unique_ptr<juce::Component> rootPage)
        : voice (std::move (voicePage)), root (std::move (rootPage))
    {
        addAndMakeVisible (*voice);
        if (root != nullptr)
            addAndMakeVisible (*root);
        setSize (MiscPanel::preferredWidth, MiscPanel::preferredHeight);
    }

    void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); }

    void resized() override
    {
        auto area = getLocalBounds();
        voice->setBounds (area.removeFromTop (voice->getHeight()).withSizeKeepingCentre (juce::jmin (area.getWidth(), voice->getWidth()), voice->getHeight()));
        if (root != nullptr)
            root->setBounds (area);
    }

private:
    std::unique_ptr<juce::Component> voice, root;
};

// The channel's Envelope / instrument settings page: FL's page for the Sampler (round 191v: every Sampler; LYNX's own
// envelopes and LFOs moved to the "Modulation (envelopes and LFOs)..." window), LYNX's own for the synth; FL's (the
// plugin voice processor's block in the generator's state) for Fruity Slicer (issue #129)
std::unique_ptr<juce::Component> makeEnvelopePage (AudioEngine& engine, const ChannelRef& ref, InstrumentKind kind)
{
    // round 190df: a sampler that runs FL's voice (an FL project's sampler: SamplerSettings::flChannel) gets FL's own
    // page, with the three tensions, the predelay and the envelope presets; its edits keep FL's voice.
    // Round 191v: so does every other Sampler. One that does not run FL's voice yet shows its own envelope, filter,
    // modulation envelopes and LFOs as FL's values (flVoiceFromLynxSampler); its first edit gives it FL's voice with
    // those values, at LYNX's own levels (SamplerSettings::flVoiceLynxLevels), so it keeps its loudness.
    if (kind == InstrumentKind::sampler)
    {
        auto voice = makeFlVoicePanel (
            engine,
            [&engine, ref] () -> std::optional<flvoice::Settings> {
                const auto* d = ref.get (engine);
                if (d == nullptr || d->instrument != InstrumentKind::sampler)
                    return std::nullopt;
                return flsamplervoice::has (d->sampler) ? flsamplervoice::read (d->sampler) : flVoiceFromLynxSampler (d->sampler);
            },
            [&engine, ref] (const flvoice::Settings& settings) {
                ref.edit (engine, [settings] (ChannelDef& d) {
                    if (d.instrument != InstrumentKind::sampler)
                        return;
                    if (! flsamplervoice::has (d.sampler))
                    {
                        d.sampler.flChannel = flChannelFromVoice (settings, false);
                        d.sampler.flVoiceLynxLevels = true;
                    }
                    flsamplervoice::write (d.sampler, settings);
                });
            },
            true);
        if (ref.index < 0) // (a Patcher node: no channel Misc)
            return voice;
        return std::make_unique<SamplerEnvelopePage> (std::move (voice), std::make_unique<MiscPanel> (engine, ref.index, true));
    }
    // Round 191v: LYNX Synth's tab is FL's plugin page too ("Plugin options" on FL's own generators): FL's voice processor
    // on its voices (SynthSettings::flVoice), at the plugins' defaults until the first edit; LYNX's own envelopes and LFOs
    // stay in the "Modulation (envelopes and LFOs)..." window
    if (kind == InstrumentKind::synth)
        return makeFlVoicePanel (
            engine,
            [&engine, ref] () -> std::optional<flvoice::Settings> {
                const auto* d = ref.get (engine);
                if (d == nullptr || d->instrument != InstrumentKind::synth)
                    return std::nullopt;
                return d->synth.flVoiceOn ? flsamplervoice::fromValues (d->synth.flVoice.data()) : flvoice::read ({});
            },
            [&engine, ref] (const flvoice::Settings& settings) {
                ref.edit (engine, [settings] (ChannelDef& d) {
                    if (d.instrument != InstrumentKind::synth)
                        return;
                    if (! d.synth.flVoiceOn)
                    {
                        const auto values = flChannelFromVoice (flvoice::read ({}), false);
                        std::copy (values.begin(), values.end(), d.synth.flVoice.begin());
                        d.synth.flVoiceOn = true;
                    }
                    flsamplervoice::toValues (d.synth.flVoice.data(), settings);
                });
            });
    if (hasEnvelopeTab (kind))
        return std::make_unique<ModulationPanel> (engine, ref);
    // round 190rt (issue #311): 3x Osc, DX10, Granulizer and BeepMap carry the plugin voice processor's block in their
    // state (core/FlVoiceBlock.h) and had no tab for it, so their envelopes (a pluck's volume decay) could not be set
    if (const auto* def = ref.get (engine); def != nullptr && def->instrument == kind && flvoiceblock::has (*def))
        return makeFlVoicePanel (
            engine,
            [&engine, ref, kind] () -> std::optional<flvoice::Settings> {
                const auto* d = ref.get (engine);
                if (d == nullptr || d->instrument != kind)
                    return std::nullopt;
                return flvoiceblock::read (*d);
            },
            [&engine, ref, kind] (const flvoice::Settings& settings) {
                ref.edit (engine, [settings, kind] (ChannelDef& d) {
                    if (d.instrument == kind)
                        flvoiceblock::write (d, settings);
                });
            });
    if (kind != InstrumentKind::fruityslicer)
        return nullptr;
    return makeFlVoicePanel (
        engine,
        [&engine, ref] () -> std::optional<flvoice::Settings> {
            const auto* def = ref.get (engine);
            if (def == nullptr || def->instrument != InstrumentKind::fruityslicer)
                return std::nullopt;
            const auto state = fslicer::parse (def->pluginState);
            return fslicer::voiceSettings (state ? *state : fslicer::State {});
        },
        [&engine, ref] (const flvoice::Settings& settings) {
            ref.edit (engine, [settings] (ChannelDef& def) {
                if (auto state = fslicer::parse (def.pluginState))
                {
                    fslicer::setVoiceSettings (*state, settings);
                    def.pluginState = fslicer::write (*state);
                }
            });
        });
}

void showModulationFor (juce::Component& from, AudioEngine& engine, int channel)
{
    // round 191v: the Sampler's Envelope / instrument tab is FL's page now; LYNX's own envelopes and LFOs (the grid of
    // knobs that tab showed) open in their own window, for the Sampler and the synth alike
    const auto* d = channel >= 0 && channel < (int) engine.getSong().channels.size() ? &engine.getSong().channels[(std::size_t) channel] : nullptr;
    if (auto* frame = from.findParentComponentOfClass<ChannelFrame>();
        frame != nullptr && frame->tabCount() >= 2 && (d == nullptr || (d->instrument != InstrumentKind::sampler && d->instrument != InstrumentKind::synth)))
        frame->showTab (1);
    else if (channel >= 0)
        openChannelModulation (engine, channel);
}

bool isModelKind (InstrumentKind kind) noexcept
{
    return kind == InstrumentKind::sakura || kind == InstrumentKind::drumpad || kind == InstrumentKind::boobass
           || kind == InstrumentKind::drumsynth || kind == InstrumentKind::harmless || kind == InstrumentKind::harmor
           || kind == InstrumentKind::gms || kind == InstrumentKind::morphine
           || kind == InstrumentKind::ogun || kind == InstrumentKind::minisynth
           || kind == InstrumentKind::dx10 || kind == InstrumentKind::kepler || kind == InstrumentKind::keplerExo || kind == InstrumentKind::poizone
           || kind == InstrumentKind::fruitkick || kind == InstrumentKind::bassdrum || kind == InstrumentKind::toxic
           || kind == InstrumentKind::threeosc
           || kind == InstrumentKind::autogun || kind == InstrumentKind::transistorbass
           || kind == InstrumentKind::simsynth || kind == InstrumentKind::wasp || kind == InstrumentKind::plucked
           || kind == InstrumentKind::beepmap || kind == InstrumentKind::sawer || kind == InstrumentKind::flkeys
           || kind == InstrumentKind::granulizer || kind == InstrumentKind::drumaxx
           || kind == InstrumentKind::slayer || kind == InstrumentKind::fruitydance || kind == InstrumentKind::sytrus || kind == InstrumentKind::pocketSuperSaw
           || kind == InstrumentKind::braid // (round 190ko: Braid's parameters as a knob list, Meld's units)
           || lynxdrums::isDrum (kind); // (round 190sy: LYNX's Kick, Snare, Clap and Hat)
}

// The instrument page of a channel or a Patcher node (null: none of its own)
std::unique_ptr<juce::Component> makeInstrumentPage (AudioEngine& engine, const ChannelRef& ref)
{
    const auto* def = ref.get (engine);
    if (def == nullptr)
        return nullptr;
    const auto kind = def->instrument;
    if (kind == InstrumentKind::fruitydance && ref.index >= 0)
        return makeDanceEditor (engine, ref.index); // round 165e
    if (kind == InstrumentKind::videoplayer)
        return makeVideoPlayerEditor (engine, ref.locate, ref.index); // round 165g
    if (kind == InstrumentKind::wavetraveller)
        return makeWaveTravellerEditor (engine, ref.locate, ref.index); // round 167f
    if (kind == InstrumentKind::fruityslicer)
        return makeFruitySlicerEditor (engine, ref.locate, ref.index); // round 180c
    if (kind == InstrumentKind::slicex)
        return makeSlicexEditor (engine, ref.locate, ref.index); // round 190r
    if (kind == InstrumentKind::fpc)
        return makeFpcEditor (engine, ref.locate, ref.index); // round 190q
    if (kind == InstrumentKind::tetra)
        return makeTetraEditor (engine, ref.locate, ref.index); // round 190hs
    if (kind == InstrumentKind::lynxModel)
        return makeLynxModelEditor (engine, ref.locate, ref.index); // round 190ni
    if (kind == InstrumentKind::directwave)
        return makeDirectWaveEditor (engine, ref.locate, ref.index); // round 190hz
    if (kind == InstrumentKind::helix)
        return makeHelixEditor (engine, ref.locate, ref.index); // round 190ja
    if (kind == InstrumentKind::synth)
        return std::make_unique<SynthPanel> (engine, ref);
    if (isModelKind (kind))
        return std::make_unique<ModelPanel> (engine, ref);
    if (kind == InstrumentKind::sampler)
        return std::make_unique<SettingsPanel> (engine, ref);
    return nullptr;
}

// Where "Align all channel editors" put every channel editor (FL stores it per channel, so editors opened later come
// up there too); empty = centred, as before.
std::optional<juce::Point<int>>& alignedChannelEditorPosition()
{
    static std::optional<juce::Point<int>> at;
    return at;
}

// Round 190he (issue #152: "the FL-engine plugins can't be made smaller"): a settings window's content at a scale of
// its own (FL's plugin menu › Scaling, core/EditorScale.h). The page keeps its own size and layout and is drawn through a
// transform; this holder is the page's size times the factor, and follows the page when it changes its size (a tab
// with another size). When the window is sized by its edge, the holder takes the new size and the factor follows.
class ScaledContent final : public juce::Component
{
public:
    ScaledContent (std::unique_ptr<juce::Component> page, int storedScale)
        : inner (std::move (page)),
          stored (storedScale),
          chosen (storedScale)
    {
        getProperties().set ("lynxScaledContent", true);
        addAndMakeVisible (*inner);
        fitToPage();
    }

    juce::Component& page() noexcept { return *inner; }
    int storedScale() const noexcept { return stored; }
    juce::Point<int> pageSize() const { return { juce::jmax (1, inner->getWidth()), juce::jmax (1, inner->getHeight()) }; }

    void setStoredScale (int newStored)
    {
        stored = chosen = newStored <= 0 ? 0 : editorscale::storedFor (newStored);
        fitToPage();
    }
    // the size in force is the user's own (an edge was drawn), not one that a small workspace asked for
    // (`drawn`: at the percent nearest to the size it has now. While it is drawn, `stored` follows from two percent on, so an edge
    // drawn slowly was kept up to one and a half beside where it was let go)
    void keepScale (bool drawn)
    {
        if (const auto percent = editorscale::percentForWidth (getWidth(), pageSize().x); drawn && percent != editorscale::percentOf (stored))
            stored = editorscale::storedFor (percent);
        chosen = stored;
    }
    void setChosen (int newChosen) { chosen = newChosen; } // (the scale the next tab opens at; the size now stays)
    std::function<void()> onPageChanged; // another tab or page size: the window looks whether it still fits (round 192c)
    juce::Rectangle<int> windowBefore;   // (the window's bounds before that change)

    // round 190xw (FL's Captionize): while the window shows its caption alone, the page keeps its scale (the window's
    // tiny content area is no new size)
    bool frozen = false;

    void resized() override
    {
        if (fitting || frozen)
            return;
        const auto size = pageSize();
        const auto factor = juce::jmax (0.05, juce::jmin ((double) getWidth() / size.x, (double) getHeight() / size.y));
        {
            // (round 192c: JUCE tells a new transform as new bounds of the page; that put the page, and the window with it, back
            // to the old scale: a docked window made smaller to fit the workspace was cut at its right and bottom)
            const juce::ScopedValueSetter<bool> busy (fitting, true);
            inner->setTransform (juce::AffineTransform::scale ((float) factor));
        }
        // (a pixel of rounding is not a new size: the window fitted to the page lands here too)
        if (const auto percent = editorscale::percentForWidth (getWidth(), size.x); std::abs (percent - editorscale::percentOf (stored)) > 1)
            stored = editorscale::storedFor (percent);
    }

    void childBoundsChanged (juce::Component* child) override
    {
        if (child != inner.get() || fitting)
            return;
        stored = chosen;
        if (const auto* window = getTopLevelComponent())
            windowBefore = window->getBounds();
        fitToPage();
        if (onPageChanged != nullptr)
            onPageChanged();
    }

private:
    void fitToPage()
    {
        const auto factor = editorscale::factorOf (stored);
        const auto size = pageSize();
        const juce::Point<int> wanted (juce::roundToInt (size.x * factor), juce::roundToInt (size.y * factor));
        {
            const juce::ScopedValueSetter<bool> busy (fitting, true);
            inner->setTopLeftPosition (0, 0);
            inner->setTransform (juce::AffineTransform::scale ((float) factor));
            setSize (wanted.x, wanted.y);
        }
        if (getWidth() != wanted.x || getHeight() != wanted.y) // (the window did not get that size: the page takes the one it has)
            resized();
    }

    std::unique_ptr<juce::Component> inner;
    int stored = 0, chosen = 0; // (the scale in force; the user's, as the project has it)
    bool fitting = false;
};

// Sizing a settings window by its edge keeps the page's proportions (the content area is the page times one factor),
// between editorscale::minPercent and maxPercent.
class PageAspectConstrainer final : public juce::ComponentBoundsConstrainer
{
public:
    explicit PageAspectConstrainer (juce::ResizableWindow& w) : window (w)
    {
        setMinimumOnscreenAmounts (0x10000, 16, 24, 16); // (as ResizableWindow's own constrainer: the title stays reachable)
    }
    std::function<juce::Point<int>()> pageSize;
    std::function<void()> onResizeEnd; // (the size is remembered once, when the drag ends)

    void resizeEnd() override
    {
        if (onResizeEnd != nullptr)
            onResizeEnd();
    }

    void checkBounds (juce::Rectangle<int>& bounds, const juce::Rectangle<int>& previous, const juce::Rectangle<int>& limits, bool top,
                      bool left, bool bottom, bool right) override
    {
        const auto page = pageSize != nullptr ? pageSize() : juce::Point<int>();
        // (only a drag of an edge keeps the proportions: a move, or the system placing the window, keeps its size)
        if (page.x <= 0 || page.y <= 0 || ! (top || left || bottom || right))
        {
            juce::ComponentBoundsConstrainer::checkBounds (bounds, previous, limits, top, left, bottom, right);
            return;
        }
        auto border = window.getContentComponentBorder();
        // (round 192c: a window of its own has the system's frame in `bounds` too; without it the page came out too low for
        // the window's width, by the title bar's height)
        if (window.isOnDesktop() && keepsProportionNow())
            if (auto* peer = window.getPeer())
                if (const auto frame = peer->getFrameSizeIfPresent())
                    border = { border.getTop() + frame->getTop(), border.getLeft() + frame->getLeft(), border.getBottom() + frame->getBottom(), border.getRight() + frame->getRight() };
        const auto w = (double) (bounds.getWidth() - border.getLeftAndRight()), h = (double) (bounds.getHeight() - border.getTopAndBottom());
        const auto sideways = left || right, upDown = top || bottom;
        auto factor = sideways && ! upDown ? w / page.x : upDown && ! sideways ? h / page.y : juce::jmax (w / page.x, h / page.y);
        factor = juce::jlimit ((double) editorscale::minPercent / editorscale::defaultPercent,
                               (double) editorscale::maxPercent / editorscale::defaultPercent, factor);
        const auto newW = juce::roundToInt (page.x * factor) + border.getLeftAndRight();
        const auto newH = juce::roundToInt (page.y * factor) + border.getTopAndBottom();
        if (left)
            bounds.setLeft (bounds.getRight() - newW);
        else
            bounds.setWidth (newW);
        if (top)
            bounds.setTop (bounds.getBottom() - newH);
        else
            bounds.setHeight (newH);
        juce::ComponentBoundsConstrainer::checkBounds (bounds, previous, limits, top, left, bottom, right); // (on screen)
    }

private:
    juce::ResizableWindow& window;
};

void openWindow (AudioEngine& engine, int channel, bool modulation);

class HeaderToggle final : public juce::Button
{
public:
    HeaderToggle() : juce::Button ("headerToggle")
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
        setClickingTogglesState (true);
        setTooltip (tr ("Show / hide the header"));
    }

    void paintButton (juce::Graphics& g, bool over, bool /*down*/) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();

        const float side = juce::jmin (bounds.getWidth(), bounds.getHeight());

        if (side <= 0.0f)
            return;

        // Gear dimensions are relative to the button size.
        const float outerRadius = side * 0.38f;
        const float rootRadius  = outerRadius * 0.68f;
        const float flankRadius = outerRadius * 0.88f;
        const float holeRadius  = outerRadius * 0.34f;

        constexpr int numTeeth = 6;
        constexpr int pointsPerTooth = 8;

        // Mechanical gear profile.
        // Flat tooth tips replace the rounded petal-like teeth.
        constexpr float toothAngles[] =
        {
            -26.0f, -20.0f, -15.0f, -12.0f,
            12.0f, 15.0f, 20.0f, 26.0f
        };

        const float radii[pointsPerTooth] =
        {
            rootRadius, rootRadius,
            flankRadius, outerRadius,
            outerRadius, flankRadius,
            rootRadius, rootRadius
        };

        juce::Array<juce::Point<float>> points;
        points.ensureStorageAllocated (numTeeth * pointsPerTooth);

        // Construct the six-tooth gear
        for (int tooth = 0; tooth < numTeeth; tooth++)
        {
            const float toothRotation = juce::MathConstants<float>::twoPi * static_cast<float> (tooth) / static_cast<float> (numTeeth);
            
            for (int i = 0; i < pointsPerTooth; i++)
            {
                const float angle = toothRotation + toothAngles[i] * juce::MathConstants<float>::pi / 180.f - juce::MathConstants<float>::halfPi;

                const float radius = radii[i];

                points.add ({ cx + std::cos (angle) * radius, cy + std::sin (angle) * radius });
            }
            
        }

        // Small corner rounding for a clean, modern appearance.
        const float cornerRadius = outerRadius * 0.045f;

        auto pointOnEdge = [] (juce::Point<float> from, juce::Point<float> to, float distance)
        {
            const float length = from.getDistanceFrom (to);

            if (length <= 0.0001f)
                return from;

            return from + (to - from) * (distance / length);
        };

        juce::Path gear;

        const int pointCount = points.size();

        for (int i = 0; i < pointCount; i++)
        {
            const auto current = points[i];
            const auto previous = points[(i + pointCount - 1) % pointCount];
            const auto next = points[(i + 1) % pointCount];
            const auto entry = pointOnEdge (current, previous, cornerRadius);
            const auto exit = pointOnEdge (current, next, cornerRadius);

            if (i == 0)
                gear.startNewSubPath (entry);
            else
                gear.lineTo (entry);

            gear.quadraticTo (current, exit);
        }
        
        gear.closeSubPath();

        // Create the circular centre hole.
        juce::Path hole;

        hole.addEllipse (-holeRadius, -holeRadius, holeRadius * 2.0f, holeRadius * 2.0f);

        // Reverse winding so the circle is subtracted from the gear.
        hole.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f).translated (cx, cy));
        
        gear.addPath (hole);

        // Preserve LYNX's existing toggle and hover colours.
        g.setColour (getToggleState() || over ? theme::colour::accent : theme::colour::textSecondary);
        g.fillPath (gear);
    }
};

// Round 190xw (C-workspace / C-channelSettings A01; FL 2026 on screen, raw/f11-f17): FL's "-" in a channel window's
// title bar, hint "Captionize": the window shrinks to its caption (the right edge stays), shows so when opened again,
// and the same button gives the whole window back. Drawn as FL's: a short line, lit while the window is a caption.
class CaptionToggle final : public juce::Button
{
public:
    CaptionToggle() : juce::Button ("captionize")
    {
        setComponentID ("channelWindow.captionize");
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
        setClickingTogglesState (true);
        setTooltip (tr ("Captionize"));
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().withSizeKeepingCentre (14.0f, 14.0f);
        if (getToggleState() || down)
        {
            g.setColour (theme::colour::accent.withAlpha (theme::alpha::strong));
            g.drawRoundedRectangle (b.reduced (0.5f), 2.5f, 1.2f);
        }
        g.setColour (getToggleState() || over ? theme::colour::accent : theme::colour::textSecondary);
        g.fillRect (juce::Rectangle<float> (b.getX() + 4.0f, b.getCentreY() - 1.0f, b.getWidth() - 8.0f, 2.0f));
    }
};

class SettingsWindow;
std::vector<std::unique_ptr<SettingsWindow>>& windows();

class SettingsWindow final : public juce::DocumentWindow, public KeepsProportion, private juce::ChangeListener
{
public:
    // `shot` (round 190in): off the desktop, in the docked look (LYNX's title bar), for the snapshot routes
    SettingsWindow (AudioEngine& engine, int c, bool modulationWindow, bool shot = false)
        : juce::DocumentWindow (tr ("Channel settings"), theme::colour::bg2, DocumentWindow::closeButton, ! shot && windowhints::addToDesktopNow),
          channel (c),
          modulation (modulationWindow),
          engineRef (engine),
          aspect (*this)
    {
        setUsingNativeTitleBar (! shot);
        // round 190mc (discussion #202): the window belongs to its channel, not to a row of the rack — a clone, an insert
        // or a move above it shifts the rows, and the window must not go on editing whatever lands on its old row
        if (const auto& song = engine.getSong(); channel >= 0 && channel < (int) song.channels.size())
        {
            instanceId = song.channels[(std::size_t) channel].instance.id;
            projectScale = song.channels[(std::size_t) channel].editorScale;
            scaleFor = lynx::utf8text::toJuce (genpresets::engineName (song.channels[(std::size_t) channel].instrument));
        }
        if (! shot)
            engine.addChangeListener (this);
        // FL names the window after the channel and its mixer track (REA round 149 [EXEC]: "FL Studio VSTi (Master)",
        // "Synth Bass (Synth Bass)")
        if (const auto& song = engine.getSong(); channel >= 0 && channel < (int) song.channels.size())
        {
            const auto& def = song.channels[(std::size_t) channel];
            const auto t = def.mixerTrack;
            const auto track = t <= 0 || t >= (int) song.mixer.size() ? tr ("Master")
                               : song.mixer[(std::size_t) t].name.empty() ? tr ("Insert {0}", { juce::String (t) })
                                                                          : lynx::utf8text::toJuce (song.mixer[(std::size_t) t].name);
            setName (lynx::utf8text::toJuce (def.name) + " (" + track + ")"
                     + (modulation ? " - " + tr ("Envelope / instrument") : juce::String()));
        }

        std::unique_ptr<juce::Component> page;
        if (modulation)
            page = std::make_unique<ModulationPanel> (engine, ChannelRef::rack (channel));
        else if (! hasChannelSettings (engine.getSong().channels[(std::size_t) channel].instrument))
            page = std::make_unique<ChannelFrame> (engine, ChannelRef::rack (channel), nullptr, nullptr); // the Misc tab alone
        else
            page = makeChannelFrame (engine, channel);
        // FL's Scaling (round 190he): the channel's own size, remembered with the project (the modulation window too)
        const auto& song = engine.getSong();
        scaled = new ScaledContent (std::move (page), song.channels[(std::size_t) channel].editorScale);
        setContentOwned (scaled, true);
        aspect.pageSize = [this] { return scaled->pageSize(); };
        aspect.onResizeEnd = [this] {
            scaled->keepScale (wantedSize (*this) == juce::Point<int> (getWidth(), getHeight())); // (not the size it was fitted to)
            remember (scaled->storedScale());
            ownScale = fittedScale = 0.0; // (the Scaling has it now: a scale drawn on Linux no longer counts, in the kept place neither)
            windowplaces::noteAgain (*this);
        };
        scaled->onPageChanged = [this] {
            const juce::Point<int> asked (getWidth(), getHeight());
            if (! captionized)
                noteFitted (*this, asked, asked); // (the new page's own size)
            if (captionized || fitDockedWindow (*this) || ! keepsProportionNow())
                return;
            // (round 192c: a window of its own too, the system's title bar counted: when the new page is larger than the screen, or
            // when the window was inside the screen and has grown past its edge or under the taskbar. One that the user had put
            // partly outside stays where it is)
            auto outer = getBounds(), was = scaled->windowBefore;
            if (auto* peer = getPeer())
                if (const auto size = peer->getFrameSizeIfPresent())
                    outer = size->addedTo (outer), was = size->addedTo (was);
            if (const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (outer); display != nullptr)
                if (const auto area = display->userArea; outer.getWidth() > area.getWidth() || outer.getHeight() > area.getHeight() || (area.contains (was) && ! area.contains (outer)))
                    fitWindowOnScreen (*this);
        };
        setConstrainer (&aspect);
        setResizable (true, false);
        getProperties().set ("lynxPageGivesSize", true); // (round 192c: its kept place gives the position alone, WindowPlaces.h)

        auto docked = shot;
        if (shot) // (as dockOrKeepAbove makes a docked window: LYNX's title bar, the close button alone)
        {
            setTitleBarButtonsRequired (juce::DocumentWindow::closeButton, false);
            setTitleBarHeight (26);
            setContentComponentSize (scaled->getWidth(), scaled->getHeight());
        }
        else
        {
            centreWithSize (getWidth(), getHeight());
            if (! modulation)
                if (const auto& at = alignedChannelEditorPosition(); at.has_value())
                    setTopLeftPosition (*at); // "Align all channel editors" set every channel's place (round 169k)
            // round 190xm (issue #487): on the desktop, placed (its kept place) and sized before it is shown (Linux)
            juce::String placeKey;
            if (const auto& channels = engine.getSong().channels; ! modulation && channel >= 0 && channel < (int) channels.size())
                placeKey = windowplaces::channelKey (channels[(std::size_t) channel].uid, channel);
            windowhints::prepare (*this, placeKey); // (PR #509: shown once, by dockOrKeepAbove below, docked or not)
            markLinkedWindow (*this, channel, -1); // FL's Auto select linked modules (round 187a)
            docked = dockOrKeepAbove (*this, true); // FL's docked plugin window (round 190ev)
        }
        // Round 190in (design190ia FW-5, details190if R8): FL's title bar — ▸ menu at the left, "Name (target)" in two
        // tones, the preset ◀ name ▶ at the right. Only LYNX's own title bar (docked) can hold them; a system title bar
        // leaves them in the frame's strip.
        if (auto* frame = dynamic_cast<ChannelFrame*> (&scaled->page()))
        {
            frame->windowItems = [safe = juce::Component::SafePointer<SettingsWindow> (this), docked] (wrappermenu::Spec& spec) {
                if (safe == nullptr)
                    return;
                spec.scaling = [safe] (juce::PopupMenu& m) {
                    if (safe != nullptr)
                        m = safe->scalingMenu();
                };
                spec.detached = ! docked; // (a window of the system's when docking is off: shown, not switched here)
            };
            if (docked)
            {
                setTitleBarTextCentred (false);
                getProperties().set ("lynxTitleTwoTone", true);
                getProperties().set ("lynxTitleTone", modulation ? 0 : 1); // (round 191m, issue #422: the instrument windows' tone)
                getProperties().set ("lynxTitleLeft", 44); // room for both titleMenu and headerToggle
                titleMenu.onClick = [this, frame] { frame->showWrapperMenu (titleMenu); };
                Component::addAndMakeVisible (titleMenu);
                // the gear (PR #248): the header shows until it hides it; each channel's window keeps the choice (rollup
                // 0.1.31 step 7, kept with the window places: ui/WindowPlaces.h)
                if (const auto& song = engine.getSong(); ! modulation && channel >= 0 && channel < (int) song.channels.size())
                    headerMemory = windowplaces::headerKey ("channel", windowplaces::channelKey (song.channels[(std::size_t) channel].uid, channel));
                headerToggle.setToggleState (windowplaces::headerHidden (headerMemory), juce::dontSendNotification);
                headerToggle.onClick = [this, frame] {
                    frame->setHeaderCollapsed (headerToggle.getToggleState());
                    windowplaces::setHeaderHidden (headerMemory, headerToggle.getToggleState());
                };
                Component::addAndMakeVisible (headerToggle);
                frame->setHeaderCollapsed (headerToggle.getToggleState());
                frame->movePresetsToTitleBar (*this);
                titlePresets = frame->presetComponent();
                getProperties().set ("lynxTitleRight", (titlePresets != nullptr ? titlePresetsWidth + 6 : 0) + captionWidth);
                // FL's Captionize (round 190xw): each channel's window keeps the choice with the window places
                if (headerMemory.isNotEmpty())
                    captionMemory = "caption" + headerMemory.fromFirstOccurrenceOf ("|", true, false);
                captionToggle.onClick = [this] { setCaptionized (captionToggle.getToggleState()); };
                Component::addAndMakeVisible (captionToggle);
                resized();
                if (windowplaces::headerHidden (captionMemory))
                {
                    captionToggle.setToggleState (true, juce::dontSendNotification);
                    setCaptionized (true);
                }
            }
        }
        givenSize = { getWidth(), getHeight() };
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<SettingsWindow> (this)] {
            if (safe != nullptr) // (from here: opening a project's windows can itself take longer than a second)
                safe->quietUntil = juce::Time::getMillisecondCounterHiRes() + 1000.0;
        });
    }

    void moved() override
    {
        juce::DocumentWindow::moved();
        noteDrawnScale();
    }

    void resized() override
    {
        juce::DocumentWindow::resized();
        noteDrawnScale();
        const auto bar = getTitleBarArea();
        if (titleMenu.isVisible())
            titleMenu.setBounds (bar.getX() + 2, bar.getY(), 18, bar.getHeight());
        if (headerToggle.isVisible())
            headerToggle.setBounds (bar.getX() + 24, bar.getY(), 18, bar.getHeight());
        auto closeX = bar.getRight();
        if (auto* close = getCloseButton())
            closeX = close->getX();
        if (captionToggle.isVisible())
            captionToggle.setBounds (closeX - captionWidth, bar.getY(), captionWidth - 2, bar.getHeight());
        if (titlePresets != nullptr && titlePresets->getParentComponent() == this)
        {
            titlePresets->setVisible (! captionized);
            auto right = closeX - 6 - (captionToggle.isVisible() ? captionWidth : 0);
            if (auto* min = getMinimiseButton(); min != nullptr && min->isVisible())
                right = juce::jmin (right, min->getX() - 6);
            titlePresets->setBounds (right - titlePresetsWidth, bar.getY() + 2, titlePresetsWidth, bar.getHeight() - 4);
        }
    }

    ~SettingsWindow() override { engineRef.removeChangeListener (this); }

    // the channel moved to another row (or went away): the window follows it to its new row, in the same place (a new
    // window: every page of the old one was made for the old row), or closes
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        const auto& song = engineRef.getSong();
        if (instanceId == 0 || (channel >= 0 && channel < (int) song.channels.size() && song.channels[(std::size_t) channel].instance.id == instanceId))
            return;
        int now = -1;
        for (int i = 0; i < (int) song.channels.size() && now < 0; ++i)
            if (song.channels[(std::size_t) i].instance.id == instanceId)
                now = i;
        instanceId = 0; // (once)
        auto* self = this;
        juce::MessageManager::callAsync ([self, safe = juce::Component::SafePointer<SettingsWindow> (this), now, mod = modulation, engine = &engineRef,
                                          at = getScreenPosition()] {
            if (safe == nullptr)
                return;
            auto& open = windows();
            open.erase (std::remove_if (open.begin(), open.end(), [self] (auto& w) { return w.get() == self; }), open.end());
            if (now < 0)
                return;
            openWindow (*engine, now, mod);
            for (auto& w : open)
                if (w->getChannel() == now && w->isModulation() == mod)
                    setWindowScreenPosition (*w, at);
        });
    }

    // (round 190mc: when this window came to the front — the preset arrows in its title bar ignore that click)
    void broughtToFront() override
    {
        getProperties().set ("lynxFrontAt", (juce::int64) juce::Time::getMillisecondCounter());
        juce::DocumentWindow::broughtToFront();
    }

    Page proportionPage() const override
    {
        const auto size = scaled != nullptr && ! captionized ? scaled->pageSize() : juce::Point<int>();
        return { size.x, size.y, 0, true };
    }

    double drawnScale() const override { return ownScale; }
    double scaleOfSize (juce::Point<int> size) const override
    {
        const auto border = getContentComponentBorder();
        const auto page = scaled != nullptr ? scaled->pageSize() : juce::Point<int>();
        if (page.x <= 0 || page.y <= 0)
            return 0.0;
        const auto scale = (size.x - border.getLeftAndRight()) / (double) page.x;
        const auto its = scale >= editorscale::factorOf (editorscale::minPercent) && scale <= editorscale::factorOf (editorscale::maxPercent)
                         && std::abs (page.y * scale - (size.y - border.getTopAndBottom())) <= 2.0;
        return its && std::abs (scale - editorscale::factorOf (projectScale)) * juce::jmax (page.x, page.y) > 2.0 ? scale : 0.0;
    }
    juce::String scaleOwner() const override { return scaleFor; }
    juce::Point<int> takeDrawnScale (double scale) override
    {
        const auto border = getContentComponentBorder();
        const auto size = scaled != nullptr ? scaled->pageSize() : juce::Point<int>();
        if (size.x <= 0 || size.y <= 0 || ! std::isfinite (scale))
            return {};
        ownScale = juce::jlimit (editorscale::factorOf (editorscale::minPercent), editorscale::factorOf (editorscale::maxPercent), scale);
        scaled->setChosen (editorscale::storedFor (juce::roundToInt (ownScale * editorscale::defaultPercent)));
        return { juce::roundToInt (size.x * ownScale) + border.getLeftAndRight(), juce::roundToInt (size.y * ownScale) + border.getTopAndBottom() };
    }

    int getChannel() const { return channel; }
    bool isModulation() const { return modulation; }
    juce::Component* page() const { return scaled != nullptr ? &scaled->page() : nullptr; }
    void closeButtonPressed() override;

    // FL's plugin menu › Scaling (PluginScalingMenu: 100 % … 400 % of the plugin's size): in the ▸ wrapper menu (round
    // 190in, R8). A right-click on the title bar renames the channel, as in FL (DF-119: "the same can be done by
    // Right-Clicking the title bar of the window"); without the Channel rack's rename (shots), it still shows Scaling.
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && e.eventComponent == this && ! isUsingNativeTitleBar() && e.y < getTitleBarHeight())
        {
            wrappermenu::Spec spec;
            if (channelWrapperItemsHandler())
                channelWrapperItemsHandler() (channel, spec);
            if (spec.rename != nullptr)
                spec.rename();
            else
                showScalingMenu();
            return;
        }
        juce::DocumentWindow::mouseDown (e);
    }

    void showScalingMenu()
    {
        juce::PopupMenu menu;
        menu.addSubMenu (tr ("Scaling"), scalingMenu());
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
    }

    juce::PopupMenu scalingMenu()
    {
        juce::PopupMenu sizes;
        const auto stored = scaled->storedScale();
        const juce::Component::SafePointer<SettingsWindow> safe (this);
        // FL's items (System is left out: LYNX's whole interface already follows the display's scale)
        sizes.addItem (tr ("Host"), true, stored == 0, [safe] {
            if (safe != nullptr)
                safe->setStoredScale (0);
        });
        for (const auto percent : editorscale::menuPercents)
            sizes.addItem (juce::String (percent) + "%", true, stored == percent, [safe, percent] {
                if (safe != nullptr)
                    safe->setStoredScale (editorscale::storedFor (percent));
            });
        return sizes;
    }

    void setStoredScale (int stored)
    {
        projectScale = stored;
        ownScale = fittedScale = 0.0;
       #if JUCE_LINUX || JUCE_BSD
        noteFitted (*this, {}, {}); // (chosen now: the size it was fitted from before would count as drawn, noteDrawnScale)
       #endif
        scaled->setStoredScale (stored);
        setContentComponentSize (scaled->getWidth(), scaled->getHeight());
        remember (stored);
        windowplaces::noteAgain (*this); // (also where the size stayed the same)
    }

    bool isCaptionized() const noexcept { return captionized; }
    void captionizeForCheck (bool on)
    {
        captionToggle.setToggleState (on, juce::dontSendNotification); // (as a click: the state, then its action)
        setCaptionized (on);
    }

    // FL's Captionize: the caption alone (the name, ▸, the buttons), right edge kept; off: the whole window again
    void setCaptionized (bool on)
    {
        if (on == captionized || scaled == nullptr)
            return;
        captionized = on;
        windowplaces::setHeaderHidden (captionMemory, on);
        // (the title's room on the right: the button alone while the presets are hidden)
        getProperties().set ("lynxTitleRight", (on || titlePresets == nullptr ? 0 : titlePresetsWidth + 6) + captionWidth);
        const auto now = getBounds();
        if (on)
        {
            fullSize = now.getWidth() > 0 ? juce::Point<int> (now.getWidth(), now.getHeight()) : fullSize;
            scaled->frozen = true;
            scaled->setVisible (false);
            setConstrainer (nullptr);
            setResizable (false, false);
            const auto font = theme::font (theme::type::body, true);
            const auto text = juce::GlyphArrangement::getStringWidthInt (font, getName());
            const auto border = getBorderThickness();
            // the whole name in the caption, as FL's: the title's left room (6 + 44 + 4), the name, the "-", and the close
            // button, whose left 1/8 JUCE keeps off the title (DocumentWindow::paint)
            const auto title = 6 + 44 + 4 + text + captionWidth + 4;
            const auto width = juce::jlimit (160, juce::jmax (160, fullSize.x), title * 8 / 7 + 32 + border.getLeftAndRight());
            setBounds (now.getRight() - width, now.getY(), width, getTitleBarHeight() + border.getTopAndBottom());
        }
        else
        {
            // (the border first: a sizeable window's is 3 px wider on each side, and JUCE adds that to the size it finds)
            setResizable (true, false);
            setBounds (now.getRight() - fullSize.x, now.getY(), fullSize.x, fullSize.y);
            setConstrainer (&aspect);
            scaled->setVisible (true);
            scaled->frozen = false;
            scaled->resized(); // (the page's scale for the size it has again)
        }
        resized();
        repaint();
    }

private:
    // Linux: JUCE calls the constrainer's resizeEnd for a system title bar on Windows and macOS only, so an edge drawn there never
    // reached the project's Scaling. The window manager's sizes say it: the page's scale (by its smaller side, as it is drawn) is
    // the user's when it is neither the Scaling nor what a fit to the screen left of it. It stays with the window's place, as
    // the size did in 0.1.35.1, and not in the Scaling: a tiling window manager's size looks the same.
    // Not the user's: sizes in the first second after the window came up, and those after a change of the screen's scale until
    // the window has come to rest (WindowHints.cpp brings its size back then); they stay so for as long as the window has them.
    void noteDrawnScale()
    {
       #if JUCE_LINUX || JUCE_BSD
        if (scaled == nullptr || captionized)
            return;
        const auto pageNow = scaled->pageSize();
        const auto border = getContentComponentBorder();
        const juce::Point<int> size (getWidth(), getHeight());
        const auto scaleOf = [&] (juce::Point<int> s) { return juce::jmin ((s.x - border.getLeftAndRight()) / (double) pageNow.x, (s.y - border.getTopAndBottom()) / (double) pageNow.y); };
        const auto alike = [&] (double a, double b) { return std::abs (a - b) * juce::jmax (pageNow.x, pageNow.y) <= 2.0; }; // (a pixel or two is a rounding)
        const auto wanted = wantedSize (*this);
        if (wanted != size)
            fittedScale = scaleOf (size); // (remembered: the window manager may give a fitted window a title bar's height more)
        auto* peer = getPeer();
        if (peer == nullptr || ! isOnDesktop() || ! isVisible() || nativechild::isAttached (*this) || isFullScreen() || isMinimised())
            return;
        const auto now = juce::Time::getMillisecondCounterHiRes();
        // (LYNX's own zoom too: the same pixels are another size then)
        if (const auto scale = peer->getPlatformScaleFactor() * (double) juce::Desktop::getInstance().getGlobalScaleFactor(); ! juce::approximatelyEqual (scale, screenScale))
        {
            screenRescaled = screenScale > 0.0;
            screenScale = scale;
            if (screenRescaled)
                quietUntil = juce::jmax (quietUntil, now + 2000.0);
        }
        const auto given = std::abs (size.x - givenSize.x) <= 2 && std::abs (size.y - givenSize.y) <= 2;
        if (size == givenSize && screenRescaled) // (still moved about on the new screen: it has not come to rest; an edge drawn slowly is no move)
            quietUntil = juce::jmax (quietUntil, now + 1000.0);
        if (now < quietUntil)
            givenSize = size;
        if (now < quietUntil || given)
            return;
        givenSize = {};
        screenRescaled = false;
        const auto scale = scaleOf (wanted);
        if (wanted == size && fittedScale > 0.0 && alike (scale, fittedScale))
            return; // (the page still as the fit left it: what was asked for before stays)
        if (wanted == size)
            fittedScale = 0.0;
        const auto drawn = ! alike (scale, editorscale::factorOf (projectScale));
        ownScale = drawn ? juce::jlimit (editorscale::factorOf (editorscale::minPercent), editorscale::factorOf (editorscale::maxPercent), scale) : 0.0;
        scaled->setChosen (drawn ? editorscale::storedFor (juce::roundToInt (ownScale * editorscale::defaultPercent)) : projectScale);
       #endif
    }

    void remember (int stored)
    {
        projectScale = stored;
        const auto& song = engineRef.getSong();
        if (channel < 0 || channel >= (int) song.channels.size() || song.channels[(std::size_t) channel].editorScale == stored)
            return;
        engineRef.editSong ([ch = channel, stored] (Song& s) {
            if (ch < (int) s.channels.size())
                s.channels[(std::size_t) ch].editorScale = stored;
        }, false);
        engineRef.markModified();
    }

    int channel;
    bool modulation;
    AudioEngine& engineRef;
    std::uint64_t instanceId = 0; // the channel's runtime identity (round 190mc)
    PageAspectConstrainer aspect;
    ScaledContent* scaled = nullptr; // (owned by the window: its content)
    // round 192c (Linux, noteDrawnScale): the page's scale from a drawn edge (0: none), the project's Scaling when the window
    // came up or got it last, the instrument both belong to, and the size nobody chose
    [[maybe_unused]] double ownScale = 0.0, fittedScale = 0.0, screenScale = 0.0, quietUntil = std::numeric_limits<double>::max();
    int projectScale = 0;
    juce::String scaleFor;
    juce::Point<int> givenSize;
    [[maybe_unused]] bool screenRescaled = false;
    wrappermenu::MenuArrow titleMenu;               // FL's ▸ in LYNX's title bar (docked)
    juce::Component* titlePresets = nullptr;        // the frame's preset bar, moved into the title bar (owned by the frame)
    HeaderToggle headerToggle; // shows/hides the frame's own header strip (docked only; lit while it is hidden)
    juce::String headerMemory; // (its key in windowplaces' hidden headers; empty: not remembered)
    CaptionToggle captionToggle;   // FL's "-" Captionize (docked only, round 190xw)
    juce::String captionMemory;    // ("caption|<place key>" in the same list; empty: not remembered)
    bool captionized = false;
    juce::Point<int> fullSize;     // (the whole window's size, for the way back)
    static constexpr int captionWidth = 22;
    static constexpr int titlePresetsWidth = 190; // the frame's preset bar, moved into the title bar (owned by the frame)
};

std::vector<std::unique_ptr<SettingsWindow>>& windows()
{
    static std::vector<std::unique_ptr<SettingsWindow>> open;
    return open;
}

void SettingsWindow::closeButtonPressed()
{
    auto* self = this;
    juce::MessageManager::callAsync ([self] {
        auto& open = windows();
        open.erase (std::remove_if (open.begin(), open.end(), [self] (auto& w) { return w.get() == self; }), open.end());
    });
}
} // namespace

namespace
{
void openWindow (AudioEngine& engine, int channel, bool modulation)
{
    for (auto& w : windows())
        if (w->getChannel() == channel && w->isModulation() == modulation)
        {
            w->toFront (true);
            return;
        }

    windows().push_back (std::make_unique<SettingsWindow> (engine, channel, modulation));
    // round 190oa (DF-130): the channel window keeps its place with the project (FL's wrapper record)
    if (const auto& channels = engine.getSong().channels; ! modulation && channel >= 0 && channel < (int) channels.size())
        windowplaces::tag (*windows().back(), windowplaces::channelKey (channels[(std::size_t) channel].uid, channel));
}
} // namespace

void alignAllChannelEditors (int selectedChannel)
{
    // FL's AlignAllChannelEditorsAction (FUN_012317c0, REA_rodada169k §2.4): the focused channel editor (else the
    // selected channel's, else the first open one) gives the place; every channel editor goes there.
    auto& open = windows();
    SettingsWindow* reference = nullptr;
    for (auto& w : open)
        if (! w->isModulation() && w->isActiveWindow())
            reference = w.get();
    for (auto& w : open)
        if (reference == nullptr && ! w->isModulation() && w->getChannel() == selectedChannel)
            reference = w.get();
    for (auto& w : open)
        if (reference == nullptr && ! w->isModulation())
            reference = w.get();
    if (reference == nullptr)
        return;
    // (on the screen: a docked editor's own position is in the main window, round 190ev)
    const auto at = reference->getScreenPosition();
    alignedChannelEditorPosition() = at;
    for (auto& w : open)
        if (! w->isModulation())
            setWindowScreenPosition (*w, at);
    reference->toFront (true);
}

void openChannelSettings (AudioEngine& engine, int channel)
{
    openWindow (engine, channel, false);
}

void openChannelMisc (AudioEngine& engine, int channel)
{
    openWindow (engine, channel, false);
    for (auto& w : windows())
        if (w->getChannel() == channel && ! w->isModulation())
            if (auto* frame = dynamic_cast<ChannelFrame*> (w->page()))
                frame->showTab (frame->tabCount() - 1);
}

void openChannelModulation (AudioEngine& engine, int channel)
{
    openWindow (engine, channel, true);
}

void closeChannelSettings()
{
    windows().clear();
}

bool hasChannelSettings (InstrumentKind kind) noexcept
{
    switch (kind)
    {
        case InstrumentKind::synth:
        case InstrumentKind::sampler:
        case InstrumentKind::audioClip:
        case InstrumentKind::controller:
        case InstrumentKind::midiOut:
        case InstrumentKind::sakura:
        case InstrumentKind::drumpad:
        case InstrumentKind::boobass:
        case InstrumentKind::drumsynth:
        case InstrumentKind::harmless:
        case InstrumentKind::harmor:
        case InstrumentKind::gms:
        case InstrumentKind::morphine:
        case InstrumentKind::ogun:
        case InstrumentKind::minisynth:
        case InstrumentKind::dx10:
        case InstrumentKind::kepler:
        case InstrumentKind::keplerExo:
        case InstrumentKind::poizone:
        case InstrumentKind::fruitkick:
        case InstrumentKind::bassdrum:
        case InstrumentKind::toxic:
        case InstrumentKind::threeosc:
        case InstrumentKind::autogun:
        case InstrumentKind::transistorbass:
        case InstrumentKind::simsynth:
        case InstrumentKind::wasp:
        case InstrumentKind::plucked:
        case InstrumentKind::beepmap:
        case InstrumentKind::sawer:
        case InstrumentKind::flkeys:
        case InstrumentKind::granulizer:
        case InstrumentKind::drumaxx:
        case InstrumentKind::slayer:
        case InstrumentKind::fruitydance:
        case InstrumentKind::sytrus:
        case InstrumentKind::soundfont:
        case InstrumentKind::layer:
        case InstrumentKind::dashboard:
        case InstrumentKind::voltage:
        case InstrumentKind::vfx:
        case InstrumentKind::wavetraveller:
        case InstrumentKind::fruityslicer:
        case InstrumentKind::slicex:
        case InstrumentKind::fpc:
        case InstrumentKind::pocketSuperSaw:
        case InstrumentKind::tetra:
        case InstrumentKind::helix:
        case InstrumentKind::braid:
        case InstrumentKind::lynxModel:
        case InstrumentKind::kick: // (round 190sy: their editor)
        case InstrumentKind::snare:
        case InstrumentKind::clap:
        case InstrumentKind::hat:
            return true;
        default:
            return false;
    }
}

bool isChannelSettingsOpen (int channel)
{
    return std::any_of (windows().begin(), windows().end(), [channel] (auto& w) { return w->getChannel() == channel && ! w->isModulation(); });
}

void closeChannelSettings (int channel)
{
    auto& open = windows();
    open.erase (std::remove_if (open.begin(), open.end(), [channel] (auto& w) { return w->getChannel() == channel && ! w->isModulation(); }),
                open.end());
}

std::unique_ptr<juce::Component> makeChannelModulationPanel (AudioEngine& engine, int channel)
{
    return std::make_unique<ModulationPanel> (engine, ChannelRef::rack (channel));
}

std::unique_ptr<juce::Component> makeChannelPrecomputePanel (AudioEngine& engine, int channel)
{
    return std::make_unique<PrecomputePanel> (engine, ChannelRef::rack (channel));
}

void setChannelPanelBasePicture (bool on)
{
    ModelPanel::baseCache = on;
}

int runChannelPanelBaseChecks (juce::Component& c)
{
    auto* panel = dynamic_cast<ModelPanel*> (&c);
    auto n = panel != nullptr && panel->runPendingBaseCheck() ? 1 : 0;
    for (auto* child : c.getChildren())
        n += runChannelPanelBaseChecks (*child);
    return n;
}

std::pair<int, int> channelBasePictureTotals() noexcept { return { ModelPanel::baseAsked, ModelPanel::baseDecided }; }

std::optional<ChannelBasePicture> channelBasePicture (juce::Component& c)
{
    if (const auto* panel = dynamic_cast<ModelPanel*> (&c))
        if (const auto r = panel->basePictureNow())
            return r;
    for (auto* child : c.getChildren())
        if (const auto r = channelBasePicture (*child))
            return r;
    return std::nullopt;
}

bool& channelBasePictureAlways() noexcept
{
    return ModelPanel::baseAlways;
}

int channelPanelsUsingBasePicture (juce::Component& c)
{
    auto n = dynamic_cast<ModelPanel*> (&c) != nullptr && dynamic_cast<ModelPanel*> (&c)->usesBasePicture() ? 1 : 0;
    for (auto* child : c.getChildren())
        n += channelPanelsUsingBasePicture (*child);
    return n;
}

int showChannelLayoutPage (juce::Component& frame, int page)
{
    if (auto* panel = dynamic_cast<ModelPanel*> (&frame); panel != nullptr && panel->pageCount() > 0)
    {
        const auto count = panel->pageCount();
        if (page >= 0 && page < count)
            panel->showPage (page);
        return count;
    }
    for (auto* child : frame.getChildren())
        if (const auto count = showChannelLayoutPage (*child, page); count > 0)
            return count;
    return 0;
}

// --- round 190zv-C1: the SuperSaw page's check hooks (selftest pocketui190yz "supersaw")
namespace sawpagecheck
{
namespace
{
sawpage::Page* pageIn (juce::Component& root)
{
    if (auto* p = dynamic_cast<sawpage::Page*> (&root))
        return p;
    for (auto* child : root.getChildren())
        if (auto* p = pageIn (*child))
            return p;
    return nullptr;
}
} // namespace

std::unique_ptr<juce::Component> make (const std::vector<float>& values)
{
    return std::make_unique<sawpage::CheckHost> (values.empty() ? pocketSuperSawDefaults() : values);
}
bool hasPage (juce::Component& root) { return pageIn (root) != nullptr; }
std::vector<int> held (juce::Component& root)
{
    auto* p = pageIn (root);
    return p != nullptr ? p->heldParams() : std::vector<int> {};
}
int tabCount() noexcept { return sawpage::Page::tabCount; }
int controlsOn (juce::Component& root, int tab, int state)
{
    auto* p = pageIn (root);
    return p != nullptr ? p->controlsOn (tab, state) : 0;
}
void showTab (juce::Component& root, int tab)
{
    if (auto* p = pageIn (root))
        p->showTab (tab);
}
juce::String shownText (juce::Component& root, int param)
{
    auto* p = pageIn (root);
    return p != nullptr ? p->shownText (param) : juce::String();
}
void setValue (juce::Component& root, int param, float v)
{
    if (auto* host = dynamic_cast<sawpage::CheckHost*> (&root); host != nullptr && param >= 0 && param < (int) host->knobs.size())
    {
        host->knobs[(std::size_t) param]->setValue (v, juce::dontSendNotification);
        host->repaint();
    }
}
juce::StringArray squeezed() { return sawpage::Page::squeezed(); }
juce::StringArray listOf (juce::Component& root, int param)
{
    auto* p = pageIn (root);
    return p != nullptr ? p->listOf (param) : juce::StringArray();
}
} // namespace sawpagecheck

int channelFrameHeaderHeight() noexcept
{
    return ChannelFrame::headerHeight;
}

std::unique_ptr<juce::Component> makeChannelWindowForShot (AudioEngine& engine, int channel, int tab)
{
    if (channel < 0 || channel >= (int) engine.getSong().channels.size())
        return nullptr;
    auto window = std::make_unique<SettingsWindow> (engine, channel, false, true);
    if (auto* frame = dynamic_cast<ChannelFrame*> (window->page()))
        frame->showTab (tab < 0 ? frame->tabCount() - 1 : tab);
    return window;
}

std::optional<bool> channelWindowHeaderShown (juce::Component& root)
{
    if (auto* frame = dynamic_cast<ChannelFrame*> (&root))
        return ! frame->isHeaderCollapsed();
    for (auto* child : root.getChildren())
        if (auto shown = channelWindowHeaderShown (*child))
            return shown;
    return std::nullopt;
}

bool pressChannelHeaderGear (juce::Component& root)
{
    for (auto* child : root.getChildren())
        if (auto* gear = dynamic_cast<HeaderToggle*> (child); gear != nullptr && gear->isVisible())
        {
            gear->setToggleState (! gear->getToggleState(), juce::dontSendNotification); // (as a click: the state, then onClick)
            if (gear->onClick)
                gear->onClick();
            return true;
        }
    for (auto* child : root.getChildren())
        if (pressChannelHeaderGear (*child))
            return true;
    return false;
}

std::optional<bool> pressChannelCaptionize (juce::Component& root)
{
    if (auto* window = dynamic_cast<SettingsWindow*> (&root))
    {
        window->captionizeForCheck (! window->isCaptionized());
        return window->isCaptionized();
    }
    return std::nullopt;
}

bool setChannelWindowScaling (juce::Component& window, int percent)
{
    auto* settings = dynamic_cast<SettingsWindow*> (&window);
    if (settings != nullptr)
        settings->setStoredScale (percent <= 0 ? 0 : editorscale::storedFor (percent));
    return settings != nullptr;
}

int channelWindowTabs (juce::Component& root)
{
    if (auto* frame = dynamic_cast<ChannelFrame*> (&root))
        return frame->tabCount();
    for (auto* child : root.getChildren())
        if (const auto tabs = channelWindowTabs (*child); tabs > 0)
            return tabs;
    return 0;
}

bool showChannelWindowTab (juce::Component& root, int tab)
{
    if (auto* frame = dynamic_cast<ChannelFrame*> (&root))
    {
        frame->showTab (tab < 0 ? frame->tabCount() - 1 : tab);
        return true;
    }
    for (auto* child : root.getChildren())
        if (showChannelWindowTab (*child, tab))
            return true;
    return false;
}

std::optional<juce::PopupMenu> channelWrapperMenu (juce::Component& root)
{
    if (auto* frame = dynamic_cast<ChannelFrame*> (&root))
        return frame->buildWrapperMenu();
    for (auto* child : root.getChildren())
        if (auto menu = channelWrapperMenu (*child))
            return menu;
    return std::nullopt;
}

std::unique_ptr<juce::Component> makeChannelHeaderControls (AudioEngine& engine, int channel)
{
    if (channel < 0 || channel >= (int) engine.getSong().channels.size())
        return nullptr;
    return std::make_unique<ChannelHeaderControls> (engine, channel);
}

// Round 191y: FL's "Miscellaneous functions" page (the wrench tab) for a hosted plugin's window: the same page as every
// channel window's Misc tab, at its own size
std::unique_ptr<juce::Component> makeChannelMiscPage (AudioEngine& engine, int channel)
{
    if (channel < 0 || channel >= (int) engine.getSong().channels.size())
        return nullptr;
    return std::make_unique<MiscPanel> (engine, channel);
}

namespace misccheck
{
static MiscPanel* find (juce::Component& root)
{
    if (auto* p = dynamic_cast<MiscPanel*> (&root))
        return p;
    for (auto* child : root.getChildren())
        if (auto* p = find (*child))
            return p;
    return nullptr;
}
} // namespace misccheck

std::vector<MiscControlInfo> miscPageControls (juce::Component& root)
{
    auto* p = misccheck::find (root);
    return p != nullptr ? p->controlsForCheck() : std::vector<MiscControlInfo>();
}

juce::String miscPageBoxText (juce::Component& root, const juce::String& id)
{
    auto* p = misccheck::find (root);
    return p != nullptr ? p->boxTextForCheck (id) : juce::String();
}

bool clickMiscArpDirection (juce::Component& root, int button)
{
    auto* p = misccheck::find (root);
    if (p != nullptr)
        p->clickArpDirectionForCheck (button);
    return p != nullptr;
}

std::vector<std::pair<juce::String, juce::String>> channelFrameTabNames (juce::Component& root)
{
    if (auto* frame = dynamic_cast<ChannelFrame*> (&root))
        return frame->tabNames();
    for (auto* child : root.getChildren())
        if (auto names = channelFrameTabNames (*child); ! names.empty())
            return names;
    return {};
}

// Issue #466 (round 190wm, checks): the TRACK box's text and its hint value in a header strip made above
std::pair<juce::String, juce::String> channelTrackBoxForCheck (juce::Component& headerControls)
{
    for (auto* c : headerControls.getChildren())
        if (auto* k = dynamic_cast<FrameKnob*> (c); k != nullptr && k->boxTextForCheck().isNotEmpty() && k->doubleClicked)
            return { k->boxTextForCheck(), k->hintValueForCheck() };
    return {};
}

int channelHeaderControlsWidth() noexcept
{
    return ChannelHeaderControls::preferredWidth;
}

std::unique_ptr<juce::Component> makeEffectHeaderControls (AudioEngine& engine, int track, int slot)
{
    if (track < 0 || track >= (int) engine.getSong().mixer.size() || slot < 0)
        return nullptr;
    return std::make_unique<EffectHeaderControls> (engine, track, slot);
}

int effectHeaderControlsWidth() noexcept
{
    return EffectHeaderControls::preferredWidth;
}

std::optional<juce::RectangleList<int>> channelPagePlaces (juce::Component& page, const juce::String& param)
{
    const auto* panel = dynamic_cast<const ModelPanel*> (&page);
    return panel != nullptr ? panel->placesOf (param) : std::nullopt;
}

bool& channelPageSkipsFonts() noexcept
{
    static bool on = false;
    return on;
}
std::vector<ChannelPageItem> channelPageItems (juce::Component& page)
{
    const auto* panel = dynamic_cast<const ModelPanel*> (&page);
    return panel != nullptr ? panel->itemsShown() : std::vector<ChannelPageItem>();
}
int channelPageItemCount (juce::Component& page)
{
    const auto* panel = dynamic_cast<const ModelPanel*> (&page);
    return panel != nullptr ? panel->itemCount() : 0;
}
int channelPageTabs (juce::Component& page)
{
    const auto* panel = dynamic_cast<const ModelPanel*> (&page);
    return panel != nullptr ? panel->pageCount() : 0;
}
void showChannelPageTab (juce::Component& page, int tab)
{
    if (auto* panel = dynamic_cast<ModelPanel*> (&page))
        panel->showPage (tab);
}
std::vector<std::pair<juce::String, float>> channelPageStates (juce::Component& page)
{
    const auto* panel = dynamic_cast<const ModelPanel*> (&page);
    return panel != nullptr ? panel->itemStates() : std::vector<std::pair<juce::String, float>>();
}

std::unique_ptr<juce::Component> makeChannelFrame (AudioEngine& engine, int channel, int tab)
{
    const auto kind = engine.getSong().channels[(std::size_t) channel].instrument;
    auto frame = std::make_unique<ChannelFrame> (engine, ChannelRef::rack (channel), makeChannelSettingsPanel (engine, channel),
                                                 makeEnvelopePage (engine, ChannelRef::rack (channel), kind));
    frame->showTab (tab < 0 ? frame->tabCount() - 1 : tab);
    return frame;
}

std::unique_ptr<juce::Component> makeChannelSettingsPanel (AudioEngine& engine, int channel)
{
    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::synth)
        return std::make_unique<SynthPanel> (engine, ChannelRef::rack (channel));
    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::controller)
    {
        if (parseKeyboardController (engine.getSong().channels[(std::size_t) channel].controllerState))
            return makeKeyboardControllerEditor (engine, channel); // round 165c (it showed the Envelope Controller's read-only page)
        return makeEnvelopeControllerEditor (engine, channel);
    }
    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::midiOut)
        return makeMidiOutEditor (engine, channel);
    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::soundfont)
        return makeSoundFontEditor (engine, channel);
    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::layer)
        return makeLayerEditor (engine, channel);
    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::dashboard)
        return makeDashboardEditor (engine, channel);
    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::voltage)
        return makeVoltageControllerEditor (engine, channel);
    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::vfx)
        return makeVfxEditor (engine, channel);
    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::fruitydance)
        return makeDanceEditor (engine, channel); // round 165e
    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::videoplayer)
        return makeVideoPlayerEditor (engine, channel); // round 165g
    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::wavetraveller)
        return makeWaveTravellerEditor (engine, channel); // round 167f
    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::fruityslicer)
        return makeFruitySlicerEditor (engine, [channel] (Song& s) -> ChannelDef* {
            return channel >= 0 && channel < (int) s.channels.size() ? &s.channels[(std::size_t) channel] : nullptr;
        }, channel); // round 180c
    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::slicex)
        return makeSlicexEditor (engine, [channel] (Song& s) -> ChannelDef* {
            return channel >= 0 && channel < (int) s.channels.size() ? &s.channels[(std::size_t) channel] : nullptr;
        }, channel); // round 190r
    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::fpc)
        return makeFpcEditor (engine, [channel] (Song& s) -> ChannelDef* {
            return channel >= 0 && channel < (int) s.channels.size() ? &s.channels[(std::size_t) channel] : nullptr;
        }, channel); // round 190q
    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::tetra)
        return makeTetraEditor (engine, [channel] (Song& s) -> ChannelDef* {
            return channel >= 0 && channel < (int) s.channels.size() ? &s.channels[(std::size_t) channel] : nullptr;
        }, channel); // round 190hs
    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::lynxModel)
        return makeLynxModelEditor (engine, [channel] (Song& s) -> ChannelDef* {
            return channel >= 0 && channel < (int) s.channels.size() ? &s.channels[(std::size_t) channel] : nullptr;
        }, channel); // round 190ni
    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::directwave)
        return makeDirectWaveEditor (engine, [channel] (Song& s) -> ChannelDef* {
            return channel >= 0 && channel < (int) s.channels.size() ? &s.channels[(std::size_t) channel] : nullptr;
        }, channel); // round 190hz
    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::helix)
        return makeHelixEditor (engine, [channel] (Song& s) -> ChannelDef* {
            return channel >= 0 && channel < (int) s.channels.size() ? &s.channels[(std::size_t) channel] : nullptr;
        }, channel); // round 190ja
    // (round 190pq: isModelKind, the one list; this copy of it missed Braid, whose channel window and LYNX Duoloom's
    // plugin editor showed the Sampler's page instead of round 190ko's knob list)
    if (isModelKind (engine.getSong().channels[(std::size_t) channel].instrument))
        return std::make_unique<ModelPanel> (engine, ChannelRef::rack (channel));

    return std::make_unique<SettingsPanel> (engine, ChannelRef::rack (channel));
}

bool hasNodeEditor (const ChannelDef& channel) noexcept
{
    return channel.instrument == InstrumentKind::synth || channel.instrument == InstrumentKind::sampler || isModelKind (channel.instrument)
           || channel.instrument == InstrumentKind::tetra || channel.instrument == InstrumentKind::helix // rounds 190hs, 190ja
           || channel.instrument == InstrumentKind::lynxModel; // round 190ni
}

std::unique_ptr<juce::Component> makeNodeChannelFrame (AudioEngine& engine, std::function<ChannelDef* (Song&)> locate)
{
    ChannelRef ref { std::move (locate), -1 };
    const auto* def = ref.get (engine);
    if (def == nullptr)
        return nullptr;
    auto page = makeInstrumentPage (engine, ref);
    if (page == nullptr)
        return nullptr;
    const auto kind = def->instrument;
    return std::make_unique<ChannelFrame> (engine, ref, std::move (page), makeEnvelopePage (engine, ref, kind));
}
std::function<void (int channel, wrappermenu::Spec&)>& channelWrapperItemsHandler()
{
    static std::function<void (int, wrappermenu::Spec&)> handler;
    return handler;
}

std::function<void (int)>& openMixerInsertHandler()
{
    static std::function<void (int)> handler;
    return handler;
}

std::function<void (const juce::File&)>& locateInBrowserHandler()
{
    static std::function<void (const juce::File&)> handler;
    return handler;
}

std::function<void (const juce::File&, InstrumentKind)>& openInNewChannelHandler()
{
    static std::function<void (const juce::File&, InstrumentKind)> handler;
    return handler;
}

namespace
{
SettingsPanel* findSamplerPage (juce::Component& c)
{
    if (auto* p = dynamic_cast<SettingsPanel*> (&c))
        return p;
    for (auto* child : c.getChildren())
        if (auto* p = findSamplerPage (*child))
            return p;
    return nullptr;
}
} // namespace

std::optional<juce::PopupMenu> samplerHistoryMenu (juce::Component& root)
{
    if (auto* p = findSamplerPage (root))
        return p->sampleHistoryMenuForShot();
    return std::nullopt;
}

bool samplerPageTurn (juce::Component& root, const juce::String& what, double value, bool shift)
{
    auto* p = findSamplerPage (root);
    return p != nullptr && p->shotTurn (what, value, shift);
}

juce::String samplerPageQuery (juce::Component& root, const juce::String& what)
{
    auto* p = findSamplerPage (root);
    if (p == nullptr)
        return {};
    if (what.startsWith ("handleAt")) // round 190im: the handle a press at a handle's drawn place takes ("start", "loopStart", "loopEnd")
        return p->handleProbeForShot (what.fromFirstOccurrenceOf ("handleAt", false, false));
    if (what == "legacy")
        return p->shotLegacyShown() ? "1" : "0";
    if (what == "mode")
        return p->shotModeText();
    if (what == "scroll")
        return juce::String (p->shotScrollStart(), 3);
    if (what == "mulText" || what == "corner" || what == "waveHint")
        return p->shotText (what);
    return p->shotEnabled (what) ? "1" : "0";
}

namespace
{
template <typename T>
T* findChild (juce::Component& c)
{
    if (auto* p = dynamic_cast<T*> (&c))
        return p;
    for (auto* child : c.getChildren())
        if (auto* p = findChild<T> (*child))
            return p;
    return nullptr;
}
} // namespace

bool channelPresetBoxAbove (const juce::Component& inPage)
{
    const auto* frame = inPage.findParentComponentOfClass<ChannelFrame>();
    const auto* bar = frame != nullptr ? frame->presets() : nullptr;
    return bar != nullptr && ! bar->isTitleLook();
}

std::unique_ptr<juce::Component> makeChannelPresetBox (AudioEngine& engine, int channel, std::function<void()> onLoaded)
{
    auto box = std::make_unique<ChannelPresetBar> (engine, channel, true);
    if (onLoaded)
        box->onLoaded = [done = std::move (onLoaded)] (const juce::String&, const juce::String&) { done(); };
    return box;
}

std::optional<juce::PopupMenu> channelPresetMenu (juce::Component& root)
{
    if (auto* bar = findChild<ChannelPresetBar> (root))
        return bar->buildMenu();
    if (auto* synth = findChild<SynthPanel> (root))
        return synth->presetBoxMenu();
    return std::nullopt;
}

bool channelPresetSave (juce::Component& root, const juce::String& name)
{
    if (auto* bar = findChild<ChannelPresetBar> (root))
        return bar->saveNamed (name);
    if (auto* synth = findChild<SynthPanel> (root))
        return synth->saveNamed (name);
    return false;
}

juce::String channelPresetName (juce::Component& root)
{
    if (auto* bar = findChild<ChannelPresetBar> (root))
        return bar->shownName();
    return {};
}

std::optional<juce::PopupMenu> samplerWaveMenu (juce::Component& root)
{
    auto* p = findSamplerPage (root);
    if (p == nullptr)
        return std::nullopt;
    return p->waveMenuForShot();
}

bool samplerFileRowPress (juce::Component& root, int button)
{
    auto* p = findSamplerPage (root);
    if (p == nullptr)
        return false;
    p->pressFileRow (button);
    return true;
}
} // namespace lynx
