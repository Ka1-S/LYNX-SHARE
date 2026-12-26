#include "ui/VocalAlignDialog.h"

#include "core/TimeStretch.h"
#include "core/TrackClips.h"
#include "core/UndoNames.h"
#include "core/VocalAlign.h"
#include "engine/AudioEngine.h"
#include "engine/SafeText.h"
#include "ui/DialogFrame.h"
#include "ui/HintBar.h"
#include "ui/I18n.h"
#include "ui/Theme.h"
#include "ui/WindowOwner.h"

#include <atomic>
#include <cmath>
#include <numeric>
#include <tuple>

namespace lynx::ui::vocalaligndlg
{
namespace
{
constexpr double binSeconds = 0.005; // the picture's overview: a peak per 5 ms of song time
constexpr double heard = 0.005;      // moves under this are "already in time"

struct Played
{
    std::shared_ptr<const SampleData> sample;
    vocalalign::Timing timing;
};

// One layer as the window found it
struct Layer
{
    std::vector<int> clips;
    std::vector<std::uint64_t> uids;
    Played first;
    double end = 0.0; // song seconds
    juce::String name;
    vocalalign::Obstacle obstacle = vocalalign::Obstacle::none;
    vocalalign::Existing existing;
    vocalalign::Window window;
    std::vector<std::pair<double, double>> keep; // song seconds
    bool on = true;
    // measured
    align::Map found;         // the aligner's map, seconds from window.from
    double further = 0.0;     // seconds: how late it seems as a whole where that is more than it may move (only told, never used)
    std::vector<float> peaks; // before, from the picture's start
    align::Map map;           // with the controls
    vocalalign::Plan plan;

    bool usable() const noexcept { return on && obstacle == vocalalign::Obstacle::none; }
    // the song second (before) that plays at `s` now
    double takeAt (double s) const { return map.empty() ? s : window.from + map.takeAt (s - window.from); }
};

struct Measured
{
    std::vector<align::Map> maps;
    std::vector<double> further; // as Layer::further
    std::vector<std::vector<float>> peaks;
    std::vector<float> lead;
};

std::vector<float> peaksOf (const std::vector<float>& x, double rate)
{
    std::vector<float> out;
    const auto step = rate * binSeconds;
    for (std::size_t k = 0; (double) k * step < (double) x.size(); ++k)
    {
        float peak = 0.0f;
        for (auto i = (std::size_t) ((double) k * step); i < std::min (x.size(), (std::size_t) ((double) (k + 1) * step)); ++i)
            peak = std::max (peak, std::abs (x[i]));
        out.push_back (peak);
    }
    return out;
}

// Measures on its thread: each layer's audio against the lead's (core/DialogueAlign)
class Aligner final : public juce::Thread
{
public:
    Aligner (std::vector<Played> l, const std::vector<Layer>& ls, double from, double seconds, double maxMove)
        : juce::Thread ("LYNX vocal align"), lead (std::move (l)), layers (ls), pictureFrom (from), pictureSeconds (seconds), most (maxMove) {}
    ~Aligner() override
    {
        giveUp();
        stopThread (20000);
    }
    void giveUp() noexcept { stop.store (true); } // (`finished` follows within a few milliseconds)

    void run() override
    {
        auto m = std::make_shared<Measured>();
        constexpr double overviewRate = 8000.0;
        std::vector<float> x ((std::size_t) (pictureSeconds * overviewRate), 0.0f);
        for (const auto& p : lead)
            vocalalign::addPlayed (*p.sample, p.timing, pictureFrom, overviewRate, x, &stop);
        m->lead = peaksOf (x, overviewRate);
        m->maps.resize (layers.size());
        m->further.resize (layers.size());
        std::shared_ptr<const align::Track> leadTrack;
        std::tuple<double, double, double> leadAt {};
        m->peaks.resize (layers.size());
        const auto wholeOf = [] (const Layer& l) { // (the pieces of a cut take play on as one)
            auto t = l.first.timing;
            t.length = l.end - t.start;
            return t;
        };
        for (std::size_t k = 0; k < layers.size() && ! stop.load(); ++k)
            if (const auto& l = layers[k]; l.first.sample != nullptr)
            {
                std::fill (x.begin(), x.end(), 0.0f);
                vocalalign::addPlayed (*l.first.sample, wholeOf (l), pictureFrom, overviewRate, x, &stop);
                m->peaks[k] = peaksOf (x, overviewRate);
            }
        if (! stop.load())
        {
            const juce::ScopedLock sl (lock);
            result = std::make_shared<Measured> (*m); // the pictures, while the words are still being matched
        }
        for (std::size_t k = 0; k < layers.size() && ! stop.load(); ++k)
        {
            const auto& l = layers[k];
            if (l.first.sample == nullptr || l.obstacle != vocalalign::Obstacle::none || lead.empty())
                continue;
            const auto whole = wholeOf (l);
            const auto rate = l.first.sample->sampleRate;
            std::vector<float> take ((std::size_t) (l.window.seconds * rate), 0.0f);
            // (the lead once for layers that lie alike)
            if (leadTrack == nullptr || leadAt != std::tuple { l.window.from, l.window.seconds, rate })
            {
                std::vector<float> guide (take.size(), 0.0f);
                for (const auto& p : lead)
                    vocalalign::addPlayed (*p.sample, p.timing, l.window.from, rate, guide, &stop);
                leadTrack = align::analysed (guide, rate, &stop);
                leadAt = { l.window.from, l.window.seconds, rate };
            }
            vocalalign::addPlayed (*l.first.sample, whole, l.window.from, rate, take, &stop);
            const auto track = align::analysed (take, rate, &stop);
            align::Options o;
            o.maxShift = most;
            o.stop = &stop;
            if (leadTrack != nullptr && track != nullptr)
            {
                m->maps[k] = align::align (*leadTrack, *track, o);
                m->further[k] = align::furtherOff (*leadTrack, *track, most, 2.0, &stop);
            }
            progress.store ((double) (k + 1) / (double) layers.size());
        }
        if (! stop.load())
        {
            const juce::ScopedLock sl (lock);
            result = std::move (m);
        }
        finished.store (true);
    }

    std::shared_ptr<Measured> take()
    {
        const juce::ScopedLock sl (lock);
        return std::move (result);
    }

    std::atomic<double> progress { 0.0 };
    std::atomic<bool> finished { false };

private:
    std::atomic<bool> stop { false };
    std::vector<Played> lead;
    std::vector<Layer> layers;
    double pictureFrom, pictureSeconds, most;
    juce::CriticalSection lock;
    std::shared_ptr<Measured> result;
};

// Renders the stretched files the song is about to ask for (the library keeps them while they are held), so the edit that
// needs them does not wait for them
class Renderer final : public juce::Thread
{
public:
    struct Job
    {
        juce::String path;
        double ratio = 1.0;
        StretchMethod method = StretchMethod::general;
        double semitones = 0.0;
        StretchMap map;
        StretchOptions options;
    };
    Renderer (SampleLibrary& l, std::vector<Job> j) : juce::Thread ("LYNX vocal align render"), library (l), jobs (std::move (j)) {}
    ~Renderer() override
    {
        giveUp();
        stopThread (60000);
    }
    void giveUp() noexcept { stop.store (true); } // (`finished` follows soon; what is held then is not all of it)
    bool gaveUp() const noexcept { return stop.load(); }
    double progress() const noexcept { return jobs.empty() ? 1.0 : (double) done.load() / (double) jobs.size(); }

    void run() override
    {
        const stretchdetail::CancelScope scope (&stop);
        for (const auto& j : jobs)
        {
            if (stop.load())
                break;
            if (auto s = library.loadStretched (j.path, j.ratio, j.method, j.semitones, j.map, j.options))
                held.push_back (std::move (s));
            ++done;
        }
        finished.store (true);
    }

    std::vector<std::shared_ptr<const SampleData>> held; // (read after `finished`)
    std::atomic<bool> finished { false };

private:
    std::atomic<bool> stop { false };
    std::atomic<int> done { 0 };
    SampleLibrary& library;
    std::vector<Job> jobs;
};

juce::TextLayout layoutOf (const juce::String& text, const juce::Font& font, juce::Colour colour, float width)
{
    juce::AttributedString s;
    s.append (text, font, colour);
    s.setWordWrap (juce::AttributedString::byWord);
    juce::TextLayout layout;
    layout.createLayout (s, std::max (10.0f, width));
    return layout;
}

int heightOf (const juce::String& text, const juce::Font& font, int width)
{
    return text.isEmpty() ? 0 : (int) std::ceil (layoutOf (text, font, juce::Colours::white, (float) width).getHeight());
}

juce::String ms (double seconds) { return juce::String (juce::roundToInt (std::abs (seconds) * 1000.0)); }

class Panel;

// A strip of the picture: the lead's (layer -1) or a layer's. The left part names it, the right part shows its audio.
class Lane final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Lane (Panel& p, int index);
    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;

    juce::ToggleButton name;

private:
    int keptAt (double seconds) const; // the kept range under a song second of the view, -1
    Panel& panel;
    int layer;
    double dragFrom = -1.0, dragTo = -1.0;
};

class Panel final : public juce::Component, public juce::KeyListener, private juce::Timer, private juce::ScrollBar::Listener
{
public:
    static constexpr int headerWidth = 240, pad = 16, leadHeight = 76, leastLane = 58;

    Panel (AudioEngine& e, std::vector<int> selected, std::function<void()> whenApplied) : engine (e), applied (std::move (whenApplied))
    {
        setOpaque (true);
        const auto& song = engine.getSong();
        for (const auto i : selected)
            if (i >= 0 && i < (int) song.playlist.size() && song.playlist[(std::size_t) i].kind == ClipKind::audio)
            {
                clips.push_back (i);
                clipUids.push_back (song.playlist[(std::size_t) i].uid);
            }
        for (const auto t : vocalalign::leadTracks (song, clips))
        {
            juce::StringArray names;
            for (const auto i : vocalalign::leadClips (song, t))
                names.addIfNotAlreadyThere (lynx::utf8text::toJuce (song.channels[(std::size_t) song.playlist[(std::size_t) i].channel].name));
            const auto track = t < (int) song.playlistTracks.size() ? lynx::utf8text::toJuce (song.playlistTracks[(std::size_t) t].name) : juce::String();
            leadBox.addItem ((track.isNotEmpty() ? track : tr ("Track {0}", { juce::String (t + 1) })) + (names.isEmpty() || names[0] == track ? juce::String() : " - " + names[0]), t + 1);
        }
        leadBox.setSelectedId (vocalalign::pickLead (song, clips) + 1, juce::dontSendNotification);
        leadBox.setTooltip (tr ("The voice the others follow. It does not change."));
        leadBox.setTitle (tr ("Lead vocal"));
        leadBox.onChange = [this] { restart(); };

        setUp (tightness, 0.0, 100.0, 1.0, 80.0, " %", tr ("Tightness"));
        // (300 ms: real doubles come out as with 1 s, and a harmony that also has words of its own keeps them near their place,
        // where 1 s pulls them onto the lead's; a layer further off says so in its row)
        setUp (mostMove, 50.0, 2000.0, 10.0, 300.0, " ms", tr ("Most it may move"));
        tightness.setTooltip (tightHint());
        mostMove.setTooltip (mostHint());
        tightness.onValueChange = [this] { shape(); };
        mostMove.onValueChange = [this] {
            restartAt = std::max<juce::uint32> (1, juce::Time::getMillisecondCounter() + 250);
            startTimerHz (30);
            update();
        };

        for (auto* b : { &before, &after })
        {
            b->setClickingTogglesState (true);
            b->setRadioGroupId (1);
            dialog::styleButton (*b, false);
            b->setColour (juce::TextButton::buttonOnColourId, theme::colour::bg6);
            b->setColour (juce::TextButton::textColourOnId, theme::colour::textPrimary);
            addAndMakeVisible (*b);
        }
        before.setButtonText (tr ("Before"));
        after.setButtonText (tr ("After (the aligned version)"));
        before.setConnectedEdges (juce::Button::ConnectedOnRight);
        after.setConnectedEdges (juce::Button::ConnectedOnLeft);
        after.setToggleState (true, juce::dontSendNotification);
        after.onClick = [this] { viewChanged(); };
        before.onClick = [this] { viewChanged(); };
        listen.onClick = [this] { setListening (! listening); };
        dialog::styleButton (listen, false);
        apply.setButtonText (tr ("Apply"));
        cancel.setButtonText (tr ("Cancel"));
        dialog::styleButton (apply, true);
        dialog::styleButton (cancel, false);
        apply.onClick = [this] { commit(); };
        cancel.onClick = [this] { close(); };
        for (auto* b : { &zoomOut, &zoomIn })
            dialog::styleButton (*b, false);
        zoomOut.setButtonText (juce::String::charToString ((juce::juce_wchar) 0x2212));
        zoomIn.setButtonText ("+");
        zoomOut.setTooltip (tr ("Zoom out"));
        zoomIn.setTooltip (tr ("Zoom in"));
        zoomOut.onClick = [this] { zoom (1.5, 0.5); };
        zoomIn.onClick = [this] { zoom (1.0 / 1.5, 0.5); };
        scroll.setAutoHide (false);
        scroll.addListener (this);
        progress.setPercentageDisplay (false);
        progress.setColour (juce::ProgressBar::foregroundColourId, theme::colour::accent);
        progress.setColour (juce::ProgressBar::backgroundColourId, theme::colour::bg4);
        for (juce::Component* c : { (juce::Component*) &listen, (juce::Component*) &apply, (juce::Component*) &cancel, (juce::Component*) &zoomOut, (juce::Component*) &zoomIn, (juce::Component*) &scroll,
                                    (juce::Component*) &tightness, (juce::Component*) &mostMove, (juce::Component*) &view })
            addAndMakeVisible (c);
        addChildComponent (progress);
        view.setViewedComponent (&stack, false);
        view.setScrollBarsShown (true, false);
        follow.setButtonText (tr ("Let the lead follow the project's tempo too, so a tempo change keeps them together"));
        follow.setTooltip (tr ("The aligned clips follow the project's tempo. The lead plays at its own speed now; at today's tempo it sounds the same either way."));
        follow.setToggleState (true, juce::dontSendNotification);
        follow.onClick = [this] { update(); };
        addChildComponent (follow);
        // (keys: Space listens, Enter applies, Esc cancels, wherever the mouse clicked last; Tab still reaches every control)
        for (juce::Component* c : { (juce::Component*) &listen, (juce::Component*) &apply, (juce::Component*) &cancel, (juce::Component*) &before, (juce::Component*) &after, (juce::Component*) &zoomIn, (juce::Component*) &zoomOut,
                                    (juce::Component*) &follow, (juce::Component*) &tightness, (juce::Component*) &mostMove, (juce::Component*) &leadBox })
            c->setMouseClickGrabsKeyboardFocus (false);
        setWantsKeyboardFocus (true);
        listen.setTooltip (tr ("Plays the song with these clips as shown (Space). Click in the lead's row to start from there."));
        setListenText();
        restart();
        setSize (980, 620);
    }

    ~Panel() override
    {
        stopTimer();
        aligner.reset();
        renderer.reset();
        endListening();
    }

    // the window's keys: right after it opens the frame has the focus, not what is in it
    bool keyPressed (const juce::KeyPress& key, juce::Component*) override { return keyPressed (key); }
    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress (juce::KeyPress::spaceKey))
        {
            if (listen.isEnabled())
                setListening (! listening);
            return true;
        }
        if (key == juce::KeyPress (juce::KeyPress::returnKey))
        {
            if (apply.isEnabled())
                commit();
            return true;
        }
        if (key == juce::KeyPress (juce::KeyPress::escapeKey))
        {
            close();
            return true;
        }
        return false;
    }

    // ---- the work ----
    int leadTrack() const { return leadBox.getSelectedId() - 1; }

    // the layers for the lead chosen now, measured from the start
    void restart()
    {
        if (aligner != nullptr && ! aligner->finished.load()) // (tick() comes back when it has ended: nothing waits here)
        {
            aligner->giveUp();
            restartAt = std::max<juce::uint32> (1, juce::Time::getMillisecondCounter());
            startTimerHz (30);
            return;
        }
        restartAt = 0;
        if (listening) // (what is measured is the song itself, not the preview)
            setListening (false);
        const auto& song = engine.getSong();
        measured = placesNow();
        auto old = std::move (layers);
        layers.clear();
        lead.clear();
        auto rest = clips;
        std::erase_if (rest, [&] (int i) { return song.playlist[(std::size_t) i].track == leadTrack(); });
        const auto load = [&] (int clip) { return engine.getSampleLibrary().load (lynx::utf8text::toJuce (song.channels[(std::size_t) song.playlist[(std::size_t) clip].channel].samplePath)); };
        for (auto& chain : vocalalign::layersOf (song, rest))
        {
            Layer l;
            const auto& c = song.playlist[(std::size_t) chain.front()];
            l.first.sample = load (chain.front());
            l.obstacle = vocalalign::obstacleOf (song, chain.front(), l.first.sample);
            if (! vocalalign::timingOf (song, chain.front(), l.first.sample, l.first.timing))
                l.first.sample = nullptr;
            l.end = vocalalign::secondsAtTick (song, (double) song.playlist[(std::size_t) chain.back()].end());
            l.name = lynx::utf8text::toJuce (song.channels[(std::size_t) c.channel].name);
            if (l.first.sample != nullptr)
            {
                l.existing = vocalalign::existingOf (song, chain.front(), l.first.timing.fileSeconds);
                auto last = l.first.timing;
                last.length = l.end - last.start;
                l.window = vocalalign::windowOf (l.first.timing, last, mostSeconds());
            }
            for (const auto i : chain)
                l.uids.push_back (song.playlist[(std::size_t) i].uid);
            for (auto& o : old) // (another lead or limit: what the user marked stays)
                if (o.uids == l.uids)
                {
                    l.keep = o.keep;
                    l.on = o.on;
                }
            l.clips = std::move (chain);
            layers.push_back (std::move (l));
        }
        ownTempo.clear();
        if (leadTrack() >= 0)
            for (const auto i : vocalalign::leadClips (song, leadTrack()))
            {
                Played p;
                p.sample = load (i);
                if (! vocalalign::timingOf (song, i, p.sample, p.timing))
                    continue;
                if (! vocalalign::followsTempo (song, i))
                {
                    ownTempo.push_back ({ i, p.timing.fileSeconds, p.timing.start, p.timing.start + p.timing.length, vocalalign::canFollowTempo (song, i, p.sample) });
                }
                lead.push_back (std::move (p));
            }
        auto from = 1.0e12, to = 0.0;
        for (const auto& l : layers)
            if (l.first.sample != nullptr)
            {
                from = std::min (from, l.window.from);
                to = std::max (to, l.window.from + l.window.seconds);
            }
        const auto fresh = pictureSeconds <= 0.0, all = ! fresh && viewSeconds > pictureSeconds - 0.01;
        pictureFrom = to > from ? from : 0.0;
        pictureSeconds = to > from ? to - from : 1.0;
        if (fresh)
        {
            viewFrom = pictureFrom;
            viewSeconds = std::min (pictureSeconds, 20.0);
        }
        setView (viewFrom, all ? pictureSeconds : viewSeconds); // (all of it stays all of it)
        leadLane.reset();
        lanes.clear();
        leadLane = std::make_unique<Lane> (*this, -1);
        leadLane->addAndMakeVisible (leadBox);
        addAndMakeVisible (*leadLane);
        for (int k = 0; k < (int) layers.size(); ++k)
        {
            lanes.push_back (std::make_unique<Lane> (*this, k));
            stack.addAndMakeVisible (*lanes.back());
        }
        leadPeaks.clear();
        progressValue = 0.0;
        aligner = std::make_unique<Aligner> (lead, layers, pictureFrom, pictureSeconds, mostSeconds());
        aligner->startThread (juce::Thread::Priority::low);
        progress.setVisible (true);
        startTimerHz (30);
        update();
        resized();
    }

    // where the clips and the lead's are now: in a live session others may move them while the window is open
    juce::String placesNow() const
    {
        juce::String s;
        const auto& song = engine.getSong();
        for (const auto& c : song.playlist)
            if (c.kind == ClipKind::audio && (c.track == leadTrack() || std::find (clipUids.begin(), clipUids.end(), c.uid) != clipUids.end()))
                s << (juce::int64) c.uid << " " << (int) (&c - song.playlist.data()) << " " << c.track << " " << c.start << " " << c.length << " " << c.offset << " " << c.stretch << " " << c.channel << " "
                  << (int) song.channels[(std::size_t) c.channel].sampler.warp.size() << " " << song.channels[(std::size_t) c.channel].sampler.stretchBeats << ";";
        return s << song.bpm;
    }

    // measures again when they are not where they were; true: they were not
    bool remeasure()
    {
        if (placesNow() == measured)
            return false;
        const auto& song = engine.getSong();
        clips.clear();
        for (std::size_t i = 0; i < song.playlist.size(); ++i)
            if (song.playlist[i].kind == ClipKind::audio && std::find (clipUids.begin(), clipUids.end(), song.playlist[i].uid) != clipUids.end())
                clips.push_back ((int) i);
        changedMeanwhile = true;
        restart();
        return true;
    }

    void takeResult()
    {
        const auto m = aligner->take();
        aligner.reset();
        showProgress();
        if (m == nullptr)
            return;
        takePeaks (*m);
        for (std::size_t k = 0; k < layers.size() && k < m->maps.size(); ++k)
        {
            layers[k].found = std::move (m->maps[k]);
            layers[k].further = m->further[k];
        }
        shape();
    }
    void takePeaks (const Measured& m)
    {
        leadPeaks = m.lead;
        for (std::size_t k = 0; k < layers.size() && k < m.peaks.size(); ++k)
            layers[k].peaks = m.peaks[k];
        repaintAll();
    }

    // the controls on what was measured
    void shape()
    {
        const auto& song = engine.getSong();
        // (a preview changed the clips: the plans are made on the song as it was)
        const auto& base = saved != nullptr ? saved->song : song;
        for (auto& l : layers)
        {
            l.map = {};
            l.plan = {};
            if (l.found.empty())
                continue;
            align::Shape s;
            s.tightness = tightness.getValue() / 100.0;
            s.most = mostSeconds();
            for (const auto& [a, b] : l.keep)
                s.keep.emplace_back (a - l.window.from, b - l.window.from);
            l.map = align::shaped (l.found, s);
            l.plan = vocalalign::planOf (base, l.clips, l.first.timing, l.map, l.window.from);
        }
        update();
        songChanged();
    }

    // the lead's clips with their own speed that play beside a layer being aligned (its others are left alone)
    auto beside() const
    {
        auto out = ownTempo;
        std::erase_if (out, [this] (const OwnTempo& o) {
            return std::none_of (layers.begin(), layers.end(), [&o] (const Layer& l) { return l.usable() && l.plan.valid() && l.first.timing.start < o.end && l.end > o.start; });
        });
        return out;
    }

    bool ready() const noexcept { return aligner == nullptr && restartAt == 0; }
    bool anything() const
    {
        return std::any_of (layers.begin(), layers.end(), [] (const Layer& l) { return l.usable() && l.plan.valid(); });
    }

    // the texts and what can be pressed
    void update()
    {
        const auto can = ready() && anything();
        apply.setEnabled (can);
        listen.setEnabled ((can || listening) && ! engine.hasSessionHistory());
        message.clear();
        if (leadBox.getNumItems() == 0)
            message = tr ("No lead vocal found. Put it on another Playlist track, at the same time as these clips.");
        else if (layers.empty())
            message = tr ("Every selected clip is on the lead's track. Select the clips that should follow it, or choose another lead.");
        else if (changedMeanwhile)
            message = tr ("Someone changed these clips meanwhile. They were measured again: look at them and press Apply.");
        else if (engine.hasSessionHistory())
            message = tr ("In a live session a preview would change the song for everyone, so Listen is off. Apply it, then undo it if you don't like it.");
        // the aligned clips follow the project's tempo; a lead that does not would come apart from them
        const auto own = beside();
        const auto possible = std::all_of (own.begin(), own.end(), [] (const OwnTempo& o) { return o.can; });
        follow.setVisible (can && ! own.empty() && possible);
        warn = can && ! own.empty() && ! (possible && follow.getToggleState());
        if (warn)
            message = (message.isEmpty() ? juce::String() : message + " ") + tr ("If you change the project's tempo later, the lead keeps its own speed and these clips don't. Align them again then.");
        for (std::size_t k = 0; k < lanes.size() && k < layers.size(); ++k)
            lanes[k]->setTooltip (statusOf (layers[k]) + (atLimit (layers[k]) ? "\n" + limitText() : juce::String()) + (layers[k].obstacle == vocalalign::Obstacle::none ? "\n" + keepHint() : juce::String()));
        warn = warn || leadBox.getNumItems() == 0 || layers.empty() || changedMeanwhile;
        resized();
    }

    // it moves as far as it may somewhere, or fits better as a whole further off
    bool atLimit (const Layer& l) const { return l.usable() && ready() && l.plan.valid() && (l.further != 0.0 || l.plan.most > 0.93 * mostSeconds()); }
    static juce::String limitText() { return tr ("It may be further off: raise \"Most it may move\"."); }

    // the text under a layer's name: its height, and where it starts in a row
    static constexpr float textWidth = (float) headerWidth - 44.0f, textGap = 2.0f;
    static float textTop (int laneHeight) { return laneHeight < 60 ? 23.0f : 29.0f; }
    float textHeight (const Layer& l) const
    {
        const auto small = theme::font (theme::type::small);
        const auto h = layoutOf (statusOf (l), small, juce::Colours::white, textWidth).getHeight();
        return atLimit (l) ? h + textGap + layoutOf (limitText(), small, juce::Colours::white, textWidth).getHeight() : h;
    }
    int leastFor (const Layer& l) const // the row with the gap under it
    {
        const auto text = (int) std::ceil (textHeight (l)) + 2;
        const auto h = 23 + text < 60 ? 23 + text : 29 + text;
        return std::max (leastLane, h + 4);
    }
    int cutTexts() const // (checks: rows lower than their text)
    {
        int n = 0;
        for (std::size_t k = 0; k < lanes.size() && k < layers.size(); ++k)
            n += textTop (lanes[k]->getHeight()) + textHeight (layers[k]) > (float) lanes[k]->getHeight() ? 1 : 0;
        return n;
    }

    juce::String statusOf (const Layer& l) const
    {
        using O = vocalalign::Obstacle;
        switch (l.obstacle)
        {
            case O::notAudio: return tr ("Its audio file was not found.");
            case O::reversed: return tr ("It plays backwards. Turn Reverse off to align it.");
            case O::notesEdited: return tr ("Its notes were edited. Aligning would lose those edits.");
            case O::ara: return tr ("An ARA plugin edits it and sets its timing.");
            case O::trimmed: return tr ("Its precomputed effects cut the file. Save it as a new audio file first.");
            case O::pitch: return tr ("It plays too fast or too slow to keep its pitch.");
            case O::none: break;
        }
        if (! l.on)
            return tr ("Stays as it is.");
        if (! ready())
            return tr ("Measuring...");
        if (! l.plan.valid())
            return {};
        juce::String t;
        // (further off than it may move, the map knows only the nearest words: no lateness from it)
        const auto late = l.found.empty() || l.further != 0.0 ? 0.0 : align::lateness (l.found);
        if (l.plan.most < heard && l.further == 0.0)
            t = tr ("Already in time.");
        else if (std::abs (late) >= 0.010)
            t = late > 0.0 ? tr ("{0} ms late. Moves by up to {1} ms.", { ms (late), ms (l.plan.most) }) : tr ("{0} ms early. Moves by up to {1} ms.", { ms (late), ms (l.plan.most) });
        else
            t = tr ("Moves by up to {0} ms.", { ms (l.plan.most) });
        if (l.existing.markers)
            t << " " << tr ("Keeps the stretch markers you set.");
        else if (l.existing.resampled)
            t << " " << tr ("Keeps the speed and pitch you set.");
        else if (l.existing.stretch)
            t << " " << tr ("Keeps the stretch you set.");
        return t;
    }

    void toggleLayer (int k, bool on)
    {
        if (k < 0 || k >= (int) layers.size())
            return;
        layers[(std::size_t) k].on = on;
        update();
        songChanged();
    }

    // a stretch of the picture as it is shown now (song seconds): the audio seen there keeps its own timing
    void keep (int k, double a, double b)
    {
        if (k < 0 || k >= (int) layers.size())
            return;
        auto& l = layers[(std::size_t) k];
        if (showsAfter())
        {
            a = l.takeAt (a);
            b = l.takeAt (b);
        }
        if (b - a < 0.02)
            return;
        std::erase_if (l.keep, [&] (std::pair<double, double>& r) {
            const auto joins = r.first <= b && r.second >= a;
            if (joins)
            {
                a = std::min (a, r.first);
                b = std::max (b, r.second);
            }
            return joins;
        });
        l.keep.emplace_back (a, b);
        shape();
    }
    void unkeep (int k, int range)
    {
        auto& r = layers[(std::size_t) k].keep;
        r.erase (r.begin() + range);
        shape();
    }

    // ---- listening: the song itself, with the layers as shown; not an undo step, taken back at the end ----
    struct Saved
    {
        Song song;                 // (its buffers are shared until they change)
        std::size_t channels = 0;  // how many the preview left
    };

    bool showsAfter() const { return after.getToggleState(); }
    std::vector<vocalalign::Plan> plans() const
    {
        std::vector<vocalalign::Plan> out;
        for (const auto& l : layers)
            if (l.usable() && l.plan.valid())
                out.push_back (l.plan);
        return out;
    }

    void viewChanged()
    {
        repaintAll();
        songChanged();
    }

    void setListening (bool on)
    {
        if (on == listening)
            return;
        listening = on;
        if (! on)
        {
            endListening();
            setListenText();
            update();
            return;
        }
        setListenText();
        auto from = 1.0e12;
        listenEnd = 0.0;
        for (const auto& l : layers)
            if (l.usable() && l.plan.valid())
            {
                from = std::min (from, l.first.timing.start);
                listenEnd = std::max (listenEnd, l.end);
            }
        from = std::max (from, firstWord() - 0.4); // (not the silence before it)
        if (viewFrom > from && viewFrom < listenEnd) // (zoomed in further on: from what is seen)
            from = viewFrom;
        listenFrom = startAt >= 0.0 ? startAt : std::max (0.0, from);
        startAt = -1.0;
        listenEnd += 0.5;
        startWhenReady = true;
        songChanged();
    }

    // where the first word starts: the lead or a layer over a tenth of its loudest (song seconds)
    double firstWord() const
    {
        auto first = 1.0e12;
        const auto look = [&] (const std::vector<float>& peaks) {
            const auto top = peaks.empty() ? 0.0f : *std::max_element (peaks.begin(), peaks.end());
            if (const auto it = std::find_if (peaks.begin(), peaks.end(), [top] (float v) { return top > 0.0f && v > 0.1f * top; }); it != peaks.end())
                first = std::min (first, pictureFrom + (double) (it - peaks.begin()) * binSeconds);
        };
        look (leadPeaks);
        for (const auto& l : layers)
            if (l.usable())
                look (l.peaks);
        return first < 1.0e11 ? first : 0.0;
    }

    // a click in the lead's row: the song plays from there
    void listenFromHere (double seconds)
    {
        if (listening && ! startWhenReady)
        {
            engine.seek (vocalalign::tickAtSecond (engine.getSong(), seconds));
            return;
        }
        if (! listen.isEnabled())
            return;
        startAt = seconds;
        if (listening)
            listenFrom = seconds;
        else
            setListening (true);
    }

    void showProgress() { progress.setVisible (aligner != nullptr || renderer != nullptr); }
    void setListenText() { listen.setButtonText (listening ? tr ("Stop") : tr ("Listen in the song")); }

    void songChanged()
    {
        if (! listening && ! committing)
            return;
        const auto wanted = committing || showsAfter() ? plans() : std::vector<vocalalign::Plan> {};
        renderAgain = renderer != nullptr && ! wanted.empty();
        if (renderer != nullptr)
            renderer->giveUp();
        if (renderAgain) // (when that one has ended)
        {
            startTimerHz (30);
            return;
        }
        if (wanted.empty())
        {
            showProgress();
            show ({});
            return;
        }
        // the stretched files first, off this thread
        auto copy = saved != nullptr ? saved->song : engine.getSong();
        std::vector<Renderer::Job> jobs;
        std::vector<int> clipsToRender;
        for (const auto& p : wanted)
            if (vocalalign::apply (copy, p))
                clipsToRender.push_back (p.pieces.front().clip);
        if (committing && followsToo()) // (the lead's too: a 4 minute one takes over 20 ms even at its own speed)
            for (const auto& [clip, seconds] : followLead (copy))
                clipsToRender.push_back (clip);
        for (const auto clip : clipsToRender)
        {
            const auto& ch = copy.channels[(std::size_t) copy.playlist[(std::size_t) clip].channel];
            const auto sample = engine.getSampleLibrary().load (lynx::utf8text::toJuce (ch.samplePath));
            if (sample == nullptr || ! (ch.sampler.stretchBeats > 0.0f))
                continue;
            // (as RackState::build asks for it)
            const auto target = ch.sampler.stretchBeats * 60.0 / std::max (1.0, copy.bpm);
            const auto ratio = target / ((double) precompute::stretchedFrames (sample, ch.sampler, true) / sample->sampleRate);
            jobs.push_back ({ lynx::utf8text::toJuce (ch.samplePath), ratio, ch.sampler.stretchMethod, (double) ch.sampler.stretchPitch,
                              warpStretchMap (ch.sampler.warp, (double) sample->frames(), sample->sampleRate, (double) std::llround ((double) sample->frames() * ratio)),
                              stretchOptionsOf (ch.sampler, ch.engineRev) });
        }
        renderer = std::make_unique<Renderer> (engine.getSampleLibrary(), std::move (jobs));
        renderer->startThread (juce::Thread::Priority::normal);
        progressValue = 0.0;
        progress.setVisible (true);
        startTimerHz (30);
    }

    bool followsToo() const { return follow.isVisible() && follow.getToggleState(); }
    // the lead's clips beside the layers follow the tempo too; returns them, with their files' seconds
    std::vector<std::pair<int, double>> followLead (Song& s) const
    {
        std::vector<std::pair<int, double>> leads;
        for (const auto& o : beside())
            leads.emplace_back (o.clip, o.fileSeconds);
        vocalalign::followTempoToo (s, leads);
        return leads;
    }

    // puts these plans into the song (none: the song as it was), without an undo step
    void show (const std::vector<vocalalign::Plan>& wanted)
    {
        if (saved == nullptr && ! wanted.empty())
        {
            saved = std::make_unique<Saved>();
            saved->song = engine.getSong();
            saved->channels = saved->song.channels.size();
        }
        if (saved != nullptr)
            engine.editSong ([this, &wanted] (Song& s) {
                takeBack (s);
                for (const auto& p : wanted)
                    vocalalign::apply (s, p);
                saved->channels = s.channels.size();
            }, false);
        if (startWhenReady)
        {
            startWhenReady = false;
            started = true;
            positionBefore = engine.getTransport().positionTicks.load();
            modeBefore = engine.getSong().mode;
            engine.editSong ([] (Song& s) { s.mode = PlayMode::song; }, false);
            engine.seek (vocalalign::tickAtSecond (engine.getSong(), listenFrom));
            engine.play(); // (no count-in, no recording: listening only)
            playedOnce = false;
            startTimerHz (30);
        }
    }

    // the clips, channels and envelopes a preview changed, as they were (only those: an edit made elsewhere stays)
    void takeBack (Song& s) const
    {
        const auto& was = saved->song;
        for (const auto& l : layers)
            for (std::size_t k = 0; k < l.clips.size(); ++k)
                if (const auto i = (std::size_t) l.clips[k]; i < s.playlist.size() && i < was.playlist.size() && s.playlist[i].uid == was.playlist[i].uid)
                {
                    s.playlist[i] = was.playlist[i];
                    if (const auto ch = (std::size_t) was.playlist[i].channel; ch < s.channels.size())
                        s.channels[ch].sampler = was.channels[ch].sampler;
                }
        if (s.channels.size() == saved->channels)
            while (s.channels.size() > was.channels.size())
                s.channels.pop_back();
        s.clipEnvelopes = was.clipEnvelopes;
    }

    void endListening()
    {
        listening = startWhenReady = false;
        renderAgain = false;
        if (renderer != nullptr)
            renderer->giveUp();
        showProgress();
        const auto wasStarted = started;
        if (started)
            engine.stop();
        started = playedOnce = false;
        if (saved != nullptr)
        {
            engine.editSong ([this] (Song& s) { takeBack (s); }, false);
            saved = nullptr;
        }
        if (wasStarted)
        {
            if (engine.getSong().mode != modeBefore)
                engine.editSong ([this] (Song& s) { s.mode = modeBefore; }, false);
            engine.seek (positionBefore);
        }
    }

    void commit()
    {
        if (committing || ! ready() || ! anything())
            return;
        endListening();
        setListenText();
        if (remeasure())
            return;
        committing = true;
        for (juce::Component* c : { (juce::Component*) &apply, (juce::Component*) &listen, (juce::Component*) &leadBox, (juce::Component*) &tightness, (juce::Component*) &mostMove })
            c->setEnabled (false);
        songChanged(); // (renders, then finishCommit)
    }

    void finishCommit()
    {
        auto done = 0;
        if (placesNow() != measured)
        {
            committing = false;
            for (juce::Component* c : { (juce::Component*) &leadBox, (juce::Component*) &tightness, (juce::Component*) &mostMove })
                c->setEnabled (true);
            remeasure();
            return;
        }
        engine.editSong (undonames::Action::clipEdit, [this, &done, wanted = plans()] (Song& s) {
            for (const auto& p : wanted)
                done += vocalalign::apply (s, p) ? 1 : 0;
            if (done > 0 && followsToo())
                followLead (s);
        });
        ui::postHint ({ done == 1 ? tr ("Aligned to the lead. Its stretch markers can be moved by hand.")
                                  : tr ("{0} layers aligned to the lead. Their stretch markers can be moved by hand.", { juce::String (done) }), {}, false, false }, 4000);
        committing = false;
        isDone = true;
        if (applied != nullptr)
            applied();
        close();
    }

    // (a worker under way ends first, in a few milliseconds: tick() closes the window then)
    void close()
    {
        const auto busy = [] (const auto& worker) { return worker != nullptr && ! worker->finished.load(); };
        if (busy (aligner))
            aligner->giveUp();
        if (busy (renderer))
            renderer->giveUp();
        closing = busy (aligner) || busy (renderer);
        if (closing)
        {
            startTimerHz (30);
            return;
        }
        stopTimer(); // (the window goes with a later message; until then nothing may be applied any more)
        committing = false;
        if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
            w->exitModalState (0);
    }

    // one step of what waits for a thread or the clock; the timer's work, also driven by the checks
    void tick()
    {
        if (closing)
        {
            close();
            return;
        }
        if (restartAt != 0 && juce::Time::getMillisecondCounter() >= restartAt)
            restart();
        if (aligner != nullptr)
        {
            progressValue = aligner->progress.load();
            if (aligner->finished.load())
                takeResult();
            else if (const auto m = aligner->take(); m != nullptr)
                takePeaks (*m);
        }
        if (renderer != nullptr && ! renderer->finished.load())
            progressValue = renderer->progress();
        else if (renderer != nullptr)
        {
            const auto gaveUp = renderer->gaveUp();
            if (! gaveUp)
                held = std::move (renderer->held);
            renderer.reset();
            showProgress();
            if (std::exchange (renderAgain, false))
            {
                songChanged();
                return;
            }
            if (gaveUp)
                return;
            if (committing)
            {
                finishCommit();
                return;
            }
            if (listening)
                show (showsAfter() ? plans() : std::vector<vocalalign::Plan> {});
        }
        if (listening && ! startWhenReady)
        {
            const auto playing = engine.getTransport().playing.load();
            const auto pending = engine.getTransport().seekRequest.load(); // (a jump the audio thread has not made yet)
            const auto at = vocalalign::secondsAtTick (engine.getSong(), pending >= 0.0 ? pending : engine.getTransport().positionTicks.load());
            playedOnce = playedOnce || playing;
            if (std::abs (at - playhead) * laneWidth() > 0.5 * viewSeconds)
            {
                playhead = at;
                repaintAll();
            }
            if (playedOnce && (! playing || at > listenEnd))
                setListening (false);
        }
        if (! listening && aligner == nullptr && renderer == nullptr && restartAt == 0)
            stopTimer();
    }

    // ---- the picture's view ----
    int laneWidth() const { return std::max (10, getWidth() - 2 * pad - headerWidth - scrollWidth()); }
    int scrollWidth() const { return stack.getHeight() > view.getHeight() ? view.getScrollBarThickness() : 0; }
    double secondsOf (int x) const { return viewFrom + (double) (x - headerWidth) / laneWidth() * viewSeconds; }
    float xOf (double s) const { return (float) headerWidth + (float) ((s - viewFrom) / viewSeconds * laneWidth()); }
    void setView (double from, double seconds)
    {
        viewSeconds = juce::jlimit (std::min (0.5, pictureSeconds), pictureSeconds, seconds);
        viewFrom = juce::jlimit (pictureFrom, pictureFrom + pictureSeconds - viewSeconds, from);
        scroll.setRangeLimits (pictureFrom, pictureFrom + pictureSeconds, juce::dontSendNotification);
        scroll.setCurrentRange (viewFrom, viewSeconds, juce::dontSendNotification);
        repaintAll();
    }
    void zoom (double by, double at) // (at: 0 the left edge ... 1 the right edge)
    {
        const auto anchor = viewFrom + at * viewSeconds;
        const auto seconds = juce::jlimit (std::min (0.5, pictureSeconds), pictureSeconds, viewSeconds * by);
        setView (anchor - at * seconds, seconds);
    }
    void scrollBarMoved (juce::ScrollBar*, double start) override { setView (start, viewSeconds); }

    void repaintAll()
    {
        repaint();
        if (leadLane != nullptr)
            leadLane->repaint();
        for (auto& l : lanes)
            l->repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg2);
        if (level < 3)
            layoutOf (intro(), theme::font (theme::type::body), theme::colour::textPrimary, (float) introArea.getWidth()).draw (g, introArea.toFloat());
        if (level < 2)
            layoutOf (keepHint(), theme::font (theme::type::small), theme::colour::textSecondary, (float) keepArea.getWidth()).draw (g, keepArea.toFloat());
        if (message.isNotEmpty())
        {
            const auto box = messageArea.toFloat();
            if (warn)
            {
                g.setColour (theme::colour::warning.withAlpha (0.14f));
                g.fillRoundedRectangle (box, 4.0f);
                g.setColour (theme::colour::warning);
                g.fillRoundedRectangle (box.withWidth (4.0f), 2.0f);
            }
            layoutOf (message, theme::font (theme::type::body), warn ? theme::colour::textPrimary : theme::colour::textSecondary, box.getWidth() - 24.0f).draw (g, box.reduced (12.0f, 6.0f));
        }
        if (legendArea.getWidth() > 0)
        {
            g.setColour (theme::colour::accent);
            g.fillRect (legendArea.getX(), legendArea.getCentreY() - 3, 12, 6);
            g.setColour (theme::colour::textSecondary);
            g.setFont (theme::font (theme::type::small));
            g.drawText (tr ("Not in time with the lead"), legendArea.withTrimmedLeft (18), juce::Justification::centredLeft, true);
        }
        for (const auto& [area, name, hint] : { std::tuple { tightArea, tr ("Tightness"), tightHint() }, std::tuple { mostArea, tr ("Most it may move"), mostHint() } })
        {
            g.setColour (theme::colour::textPrimary);
            g.setFont (theme::font (theme::type::body, true));
            g.drawText (name, area.withHeight (20), juce::Justification::centredLeft, true);
            if (level < 1)
                layoutOf (hint, theme::font (theme::type::small), theme::colour::textSecondary, (float) area.getWidth()).draw (g, area.withTrimmedTop (48).toFloat());
        }
    }

    // Lays everything out with the hint lines that fit: a short window gives them up (they stay as tooltips) before a layer
    void resized() override
    {
        if (getWidth() < 100 + 2 * pad)
            return;
        const auto wanted = juce::jlimit (1, 3, (int) lanes.size()) * leastLane;
        for (level = 0; level < 4; ++level)
            if (layOut() >= wanted)
                break;
        if (level == 4)
            level = 3;
        repaintAll();
    }

    int layOut() // -> the height left for the layers
    {
        const auto w = getWidth() - 2 * pad;
        const auto small = theme::font (theme::type::small), body = theme::font (theme::type::body);
        auto y = level >= 1 ? 10 : pad;
        introArea = { pad, y, w, level >= 3 ? 0 : heightOf (intro(), body, w) };
        y = introArea.getBottom() + (level >= 3 ? 0 : level >= 1 ? 6 : 10);
        // from the bottom up: buttons, a message, the controls; the picture takes the rest
        auto bottom = getHeight() - (level >= 1 ? 10 : pad);
        const auto widthOf = [] (juce::TextButton& b, int least) { return std::max (least, b.getBestWidthForHeight (28) + 20); };
        const auto x = getWidth() - pad;
        const auto cw = widthOf (cancel, 90), aw = widthOf (apply, 100);
        cancel.setBounds (x - cw, bottom - 28, cw, 28);
        apply.setBounds (x - cw - 8 - aw, bottom - 28, aw, 28);
        const auto toggle = std::max (widthOf (before, 74), widthOf (after, 74));
        before.setBounds (pad, bottom - 28, toggle, 28);
        after.setBounds (pad + toggle, bottom - 28, toggle, 28);
        listen.setBounds (pad + 2 * toggle + 10, bottom - 28, widthOf (listen, 120), 28);
        progress.setBounds (listen.getRight() + 14, bottom - 18, std::max (20, apply.getX() - listen.getRight() - 28), 8);
        bottom -= 28 + (level >= 1 ? 6 : 10);
        if (message.isNotEmpty())
        {
            const auto h = heightOf (message, body, w - 24) + 12;
            messageArea = { pad, bottom - h, w, h };
            bottom -= h + 6;
        }
        if (follow.isVisible())
        {
            follow.setBounds (pad - 4, bottom - 24, w + 4, 24);
            bottom -= 24 + (level >= 1 ? 2 : 6);
        }
        const auto half = (w - 24) / 2;
        const auto controls = level >= 1 ? 45 : 50 + std::max (heightOf (tightHint(), small, half), heightOf (mostHint(), small, half));
        tightArea = { pad, bottom - controls, half, controls };
        mostArea = { pad + half + 24, bottom - controls, half, controls };
        tightness.setBounds (tightArea.getX() - 4, tightArea.getY() + 21, half + 4, 24);
        mostMove.setBounds (mostArea.getX() - 4, mostArea.getY() + 21, half + 4, 24);
        bottom -= controls + (level >= 1 ? 2 : 8);
        const auto kh = level >= 2 ? 0 : heightOf (keepHint(), small, w);
        keepArea = { pad, bottom - kh, w, kh };
        bottom -= kh + (kh > 0 ? 6 : 0);
        zoomIn.setBounds (getWidth() - pad - 24, bottom - 20, 24, 20);
        zoomOut.setBounds (getWidth() - pad - 50, bottom - 20, 24, 20);
        const auto legendWidth = 20 + juce::GlyphArrangement::getStringWidthInt (theme::font (theme::type::small), tr ("Not in time with the lead"));
        legendArea = { pad, bottom - 20, std::max (headerWidth - 12, legendWidth), 20 }; // (whole in every language; the scroll bar gives way)
        const auto scrollLeft = legendArea.getRight() + 12;
        scroll.setBounds (scrollLeft, bottom - 16, std::max (20, zoomOut.getX() - 8 - scrollLeft), 12);
        bottom -= 24;
        const auto top = level >= 1 ? 62 : leadHeight;
        if (leadLane != nullptr)
            leadLane->setBounds (pad, y, w, top);
        y += top + 4;
        view.setBounds (pad, y, w, std::max (40, bottom - y));
        // rows of one height, but none lower than its text needs
        std::vector<int> least;
        for (std::size_t k = 0; k < lanes.size(); ++k)
            least.push_back (k < layers.size() ? leastFor (layers[k]) : leastLane);
        const auto total = [&] (int each) {
            return std::accumulate (least.begin(), least.end(), 0, [each] (int sum, int need) { return sum + std::max (need, each); });
        };
        auto each = 132;
        while (each > leastLane && total (each) > view.getHeight())
            --each;
        const auto all = total (each);
        stack.setSize (w - (all > view.getHeight() ? view.getScrollBarThickness() : 0), std::max (all, view.getHeight()));
        for (std::size_t k = 0, at = 0; k < lanes.size(); ++k)
        {
            const auto h = std::max (least[k], each);
            lanes[k]->setBounds (0, (int) at, stack.getWidth(), h - 4);
            at += (std::size_t) h;
        }
        return bottom - y;
    }

    AudioEngine& engine;
    std::vector<Layer> layers;
    std::vector<float> leadPeaks;
    double pictureFrom = 0.0, pictureSeconds = 0.0, viewFrom = 0.0, viewSeconds = 1.0, playhead = -1.0;
    bool listening = false, committing = false, isDone = false;
    juce::ComboBox leadBox;
    juce::Slider tightness { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight }, mostMove { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::TextButton before, after, listen, apply, cancel;
    juce::ToggleButton follow;

    static juce::String keepHint() { return tr ("Different words somewhere? Drag over them in a layer: they stay where they are. Click the marked part to undo that."); }

private:
    static juce::String intro() { return tr ("Lines up doubles and harmonies with the lead vocal, word by word. Only the timing changes."); }
    static juce::String tightHint() { return tr ("How closely the words follow the lead. Lower keeps more of each singer's own feel."); }
    static juce::String mostHint() { return tr ("How far off a word may be. Raise it if a layer is far off, lower it if words jump to the wrong place."); }
    double mostSeconds() const { return mostMove.getValue() / 1000.0; }

    void setUp (juce::Slider& s, double lo, double hi, double step, double value, const juce::String& suffix, const juce::String& name)
    {
        s.setRange (lo, hi, step);
        s.setValue (value, juce::dontSendNotification);
        s.setDoubleClickReturnValue (true, value);
        s.setTextValueSuffix (suffix);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 78, 22);
        s.setTitle (name);
        if (hi > 1000.0)
            s.setSkewFactorFromMidPoint (400.0);
    }

    void timerCallback() override { tick(); }

    std::function<void()> applied;
    std::vector<int> clips;
    std::vector<std::uint64_t> clipUids;
    juce::String measured;
    bool changedMeanwhile = false;
    std::vector<Played> lead;
    struct OwnTempo
    {
        int clip = -1;
        double fileSeconds = 0.0, start = 0.0, end = 0.0;
        bool can = false; // follow the tempo without a change to hear
    };
    std::vector<OwnTempo> ownTempo; // the lead's clips that play at their file's own speed
    bool warn = false, startWhenReady = false, started = false, playedOnce = false;
    std::unique_ptr<Lane> leadLane;
    std::vector<std::unique_ptr<Lane>> lanes;
    juce::Component stack;
    juce::Viewport view;
    juce::ScrollBar scroll { false };
    juce::TextButton zoomOut, zoomIn;
    double progressValue = 0.0;
    juce::ProgressBar progress { progressValue };
    juce::String message;
    int level = 0; // which hint lines are left out (layOut)
    juce::Rectangle<int> legendArea, introArea, keepArea, messageArea, tightArea, mostArea;
    juce::uint32 restartAt = 0;
    bool closing = false, renderAgain = false;
    double startAt = -1.0, listenFrom = 0.0, listenEnd = 0.0, positionBefore = 0.0;
    PlayMode modeBefore = PlayMode::song;
    std::unique_ptr<Saved> saved;
    std::vector<std::shared_ptr<const SampleData>> held;
    std::unique_ptr<Aligner> aligner;
    std::unique_ptr<Renderer> renderer;
};

Lane::Lane (Panel& p, int index) : panel (p), layer (index)
{
    setOpaque (true);
    setComponentID ("lane" + juce::String (index));
    if (layer < 0)
        return;
    auto& l = panel.layers[(std::size_t) layer];
    name.setButtonText (l.name);
    name.setToggleState (l.on && l.obstacle == vocalalign::Obstacle::none, juce::dontSendNotification);
    name.setEnabled (l.obstacle == vocalalign::Obstacle::none);
    name.setTooltip (l.name);
    name.setMouseClickGrabsKeyboardFocus (false);
    name.onClick = [this] { panel.toggleLayer (layer, name.getToggleState()); };
    addAndMakeVisible (name);
}

void Lane::resized()
{
    if (layer < 0)
        panel.leadBox.setBounds (10, getHeight() < 70 ? 28 : 30, Panel::headerWidth - 24, 26);
    else
        name.setBounds (6, getHeight() < 60 ? 1 : 5, Panel::headerWidth - 16, 22);
}

void Lane::paint (juce::Graphics& g)
{
    using namespace theme::colour;
    g.fillAll (bg3);
    const auto r = getLocalBounds();
    const auto* l = layer >= 0 ? &panel.layers[(std::size_t) layer] : nullptr;
    if (l == nullptr)
    {
        g.setColour (textPrimary);
        g.setFont (theme::font (theme::type::body, true));
        g.drawText (tr ("Lead vocal"), 12, 6, Panel::headerWidth - 24, 20, juce::Justification::centredLeft, true);
    }
    else
    {
        const auto blocked = l->obstacle != vocalalign::Obstacle::none;
        const auto small = theme::font (theme::type::small);
        const auto top = Panel::textTop (r.getHeight());
        const auto status = layoutOf (panel.statusOf (*l), small, blocked ? warning : textSecondary, Panel::textWidth);
        const auto place = [&] (float y) { return juce::Rectangle<float> (32.0f, y, (float) Panel::headerWidth - 42.0f, (float) r.getHeight()); };
        status.draw (g, place (top));
        if (panel.atLimit (*l)) // (in the colour of a warning)
        {
            layoutOf (Panel::limitText(), small, warning, Panel::textWidth).draw (g, place (top + status.getHeight() + Panel::textGap));
            g.setColour (warning);
            g.fillRect (0, 0, 3, r.getHeight());
        }
    }
    const auto area = r.withTrimmedLeft (Panel::headerWidth).withWidth (panel.laneWidth());
    juce::Graphics::ScopedSaveState keepClip (g);
    g.reduceClipRegion (area);
    g.setColour (bg0);
    g.fillRect (area);
    constexpr int stripHeight = 8;
    const auto wave = area.withTrimmedBottom (l != nullptr ? stripHeight + 1 : 0);
    const auto mid = (float) wave.getCentreY(), half = (float) wave.getHeight() * 0.5f - 3.0f;
    const auto draw = [&] (const std::vector<float>& peaks, juce::Colour colour, const std::function<double (double)>& timeOf) {
        if (peaks.empty())
            return;
        const auto top = std::max (1.0e-4f, *std::max_element (peaks.begin(), peaks.end()));
        g.setColour (colour);
        auto t0 = timeOf (panel.secondsOf (area.getX()));
        for (int x = area.getX(); x < area.getRight(); ++x)
        {
            const auto t1 = timeOf (panel.secondsOf (x + 1));
            const auto a = (long) std::floor ((t0 - panel.pictureFrom) / binSeconds), b = std::max (a + 1, (long) std::ceil ((t1 - panel.pictureFrom) / binSeconds));
            auto peak = 0.0f;
            for (auto k = std::max (0L, a); k < std::min (b, (long) peaks.size()); ++k)
                peak = std::max (peak, peaks[(std::size_t) k]);
            t0 = t1;
            // (a square root keeps quiet words visible)
            if (const auto h = std::sqrt (peak / top) * half; h > 0.5f)
                g.fillRect ((float) x, mid - h, 1.0f, 2.0f * h);
        }
    };
    const auto same = [] (double s) { return s; };
    if (l == nullptr)
        draw (panel.leadPeaks, accent, same);
    else
    {
        // In red behind it, the same audio where the lead has those words: as loud as the layer, so red that shows is time and
        // not level (the lead itself, sung louder or softer, would show red everywhere). The strip below tells how far off
        // the words are at any zoom, by its height, so it reads without telling red from green.
        const auto ready = l->usable() && ! l->found.empty();
        const auto now = [&] (double s) { return ready && panel.showsAfter() ? l->takeAt (s) : s; };
        const auto wanted = [&] (double s) { return l->window.from + l->found.takeAt (s - l->window.from); };
        const auto kept = [l] (double s) { return std::any_of (l->keep.begin(), l->keep.end(), [s] (const auto& range) { return s >= range.first && s <= range.second; }); };
        if (ready)
            draw (l->peaks, accent, [&] (double s) { return kept (s) ? now (s) : wanted (s); });
        draw (l->peaks, l->usable() ? automation.brighter (0.35f) : textDisabled, now);
        if (ready && ! l->peaks.empty())
        {
            // (for the eye only: nothing may read this back to decide what is aligned, or how much)
            const auto quiet = 0.03f * *std::max_element (l->peaks.begin(), l->peaks.end());
            g.setColour (accent);
            for (int x = area.getX(); x < area.getRight(); ++x)
            {
                const auto s = panel.secondsOf (x);
                const auto k = (long) std::floor ((now (s) - panel.pictureFrom) / binSeconds);
                const auto off = std::abs (wanted (s) - now (s));
                if (k < 0 || k >= (long) l->peaks.size() || l->peaks[(std::size_t) k] < quiet || off < 0.012 || kept (s))
                    continue;
                const auto h = (float) stripHeight * (float) std::min (1.0, off / 0.1);
                g.fillRect ((float) x, (float) area.getBottom() - 1.0f - h, 1.0f, h);
            }
        }
        const auto band = [&] (double a, double b, bool fixed) {
            const auto box = juce::Rectangle<float>::leftTopRightBottom (panel.xOf (a), (float) area.getY(), panel.xOf (b), (float) area.getBottom());
            g.setColour (info.withAlpha (fixed ? 0.22f : 0.30f));
            g.fillRect (box);
            g.setColour (info);
            g.drawRect (box, 1.0f);
            if (fixed && box.getWidth() > 30.0f)
            {
                g.setFont (theme::font (theme::type::caption, true));
                const auto text = tr ("Stays");
                const auto width = std::min (box.getWidth() - 6.0f, juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text) + 10.0f);
                g.setColour (info);
                g.fillRoundedRectangle (box.getX() + 3.0f, box.getY() + 3.0f, width, 16.0f, 3.0f);
                g.setColour (bg0);
                g.drawText (text, juce::Rectangle<float> (box.getX() + 3.0f, box.getY() + 3.0f, width, 16.0f), juce::Justification::centred, true);
            }
        };
        for (const auto& [a, b] : l->keep)
            band (a, b, true);
        if (dragFrom >= 0.0)
            band (std::min (dragFrom, dragTo), std::max (dragFrom, dragTo), false);
    }
    if (panel.listening && panel.playhead >= 0.0)
    {
        const auto x = panel.xOf (panel.playhead);
        g.setColour (bg0);
        g.fillRect (x - 2.0f, (float) area.getY(), 4.0f, (float) area.getHeight());
        g.setColour (juce::Colours::white);
        g.fillRect (x - 1.0f, (float) area.getY(), 2.0f, (float) area.getHeight());
    }
}

int Lane::keptAt (double seconds) const
{
    const auto& keep = panel.layers[(std::size_t) layer].keep;
    for (std::size_t k = 0; k < keep.size(); ++k)
        if (seconds >= keep[k].first && seconds <= keep[k].second)
            return (int) k;
    return -1;
}

void Lane::mouseMove (const juce::MouseEvent& e)
{
    const auto can = layer >= 0 && e.x >= Panel::headerWidth && panel.layers[(std::size_t) layer].usable();
    if (layer < 0)
    {
        setMouseCursor (e.x >= Panel::headerWidth && panel.listen.isEnabled() ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        return;
    }
    setMouseCursor (! can ? juce::MouseCursor::NormalCursor : keptAt (panel.secondsOf (e.x)) >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::IBeamCursor);
}

void Lane::mouseDown (const juce::MouseEvent& e)
{
    dragFrom = -1.0;
    if (layer < 0 && e.x >= Panel::headerWidth && e.mods.isLeftButtonDown() && ! panel.committing)
        panel.listenFromHere (panel.secondsOf (e.x));
    if (layer >= 0 && e.x >= Panel::headerWidth && panel.layers[(std::size_t) layer].usable() && ! panel.committing)
        dragFrom = dragTo = panel.secondsOf (e.x);
}

void Lane::mouseDrag (const juce::MouseEvent& e)
{
    if (dragFrom < 0.0)
        return;
    dragTo = panel.secondsOf (std::max (Panel::headerWidth, e.x));
    repaint();
}

void Lane::mouseUp (const juce::MouseEvent& e)
{
    if (dragFrom < 0.0)
        return;
    const auto a = std::min (dragFrom, dragTo), b = std::max (dragFrom, dragTo);
    dragFrom = -1.0;
    if (e.getDistanceFromDragStart() < 4)
    {
        if (const auto k = keptAt (a); k >= 0)
            panel.unkeep (layer, k);
    }
    else
        panel.keep (layer, a, b);
    repaint();
}

void Lane::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
        panel.zoom (std::pow (2.0, (double) -w.deltaY), juce::jlimit (0.0, 1.0, (double) (e.x - Panel::headerWidth) / panel.laneWidth()));
    else if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
        panel.setView (panel.viewFrom - (std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY) * 0.5 * panel.viewSeconds, panel.viewSeconds);
    else
        juce::Component::mouseWheelMove (e, w);
}

Panel* panelOf (juce::Component& c) { return dynamic_cast<Panel*> (&c); }

template <typename Done>
bool waitUntil (Panel& p, int timeoutMs, Done&& done)
{
    const auto until = juce::Time::getMillisecondCounter() + (juce::uint32) std::max (0, timeoutMs);
    while (! done())
    {
        if (juce::Time::getMillisecondCounter() > until)
            return false;
        juce::Thread::sleep (3);
        p.tick();
    }
    return true;
}
} // namespace

juce::String title() { return tr ("Align to a lead vocal"); }

bool canUse (AudioEngine& engine, const std::vector<int>& clips)
{
    const auto& song = engine.getSong();
    return std::any_of (clips.begin(), clips.end(), [&] (int i) { return i >= 0 && i < (int) song.playlist.size() && song.playlist[(std::size_t) i].kind == ClipKind::audio; });
}

void open (AudioEngine& engine, std::vector<int> clips, std::function<void()> applied)
{
    if (! canUse (engine, clips))
        return;
    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = title();
    o.content.setOwned (new Panel (engine, std::move (clips), std::move (applied)));
    o.dialogBackgroundColour = theme::colour::bg2;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = true;
    auto* panel = static_cast<Panel*> (o.content.get());
    if (auto* w = o.launchAsync())
    {
        w->addKeyListener (panel);
        // (150 % on a 1366 x 768 screen leaves about 910 x 480)
        const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
        const auto area = display != nullptr ? display->userArea : juce::Rectangle<int> (0, 0, 1366, 768);
        w->setResizeLimits (std::min (760, area.getWidth() - 20), std::min (440, area.getHeight() - 50), 4000, 3000);
        if (w->getHeight() > area.getHeight() - 40 || w->getWidth() > area.getWidth() - 20)
            w->centreWithSize (std::min (w->getWidth(), area.getWidth() - 20), std::min (w->getHeight(), area.getHeight() - 40));
        keepAboveMainWindow (*w);
    }
}

std::unique_ptr<juce::Component> makePanel (AudioEngine& engine, std::vector<int> clips)
{
    return canUse (engine, clips) ? std::make_unique<Panel> (engine, std::move (clips), std::function<void()> {}) : nullptr;
}

bool waitForAnalysis (juce::Component& c, int timeoutMs)
{
    auto* p = panelOf (c);
    return p != nullptr && waitUntil (*p, timeoutMs, [p] { return p->ready(); });
}

bool setControl (juce::Component& c, const juce::String& name, double value)
{
    auto* p = panelOf (c);
    if (p == nullptr)
        return false;
    if (name == "tightness")
        p->tightness.setValue (value, juce::sendNotificationSync);
    else if (name == "most")
        p->mostMove.setValue (value, juce::sendNotificationSync);
    else if (name == "after")
        (value > 0.5 ? p->after : p->before).setToggleState (true, juce::sendNotificationSync);
    else if (name == "lead")
        p->leadBox.setSelectedId ((int) value + 1, juce::sendNotificationSync);
    else if (name == "follow")
        p->follow.setToggleState (value > 0.5, juce::sendNotificationSync);
    else if (name == "listen")
        p->setListening (value > 0.5);
    else
        return false;
    return true;
}

double controlValue (juce::Component& c, const juce::String& name)
{
    auto* p = panelOf (c);
    if (p == nullptr)
        return 0.0;
    return name == "tightness" ? p->tightness.getValue() : name == "most" ? p->mostMove.getValue() : name == "after" ? (p->showsAfter() ? 1.0 : 0.0) : name == "lead" ? (double) p->leadTrack() : name == "moves" ? (p->layers.empty() ? 0.0 : p->layers.front().plan.most * 1000.0)
         : name == "follow" ? (p->follow.isVisible() ? (p->follow.getToggleState() ? 1.0 : 0.0) : -1.0) : name == "playhead" ? p->playhead
         : name == "kept" ? (double) std::accumulate (p->layers.begin(), p->layers.end(), (std::size_t) 0, [] (std::size_t n, const Layer& l) { return n + l.keep.size(); })
         : name == "cut" ? (double) p->cutTexts() : p->listening ? 1.0 : 0.0;
}

int layerCount (juce::Component& c)
{
    auto* p = panelOf (c);
    return p != nullptr ? (int) p->layers.size() : 0;
}

juce::String statusOf (juce::Component& c, int layer)
{
    auto* p = panelOf (c);
    return p != nullptr && layer >= 0 && layer < (int) p->layers.size() ? p->statusOf (p->layers[(std::size_t) layer]) + (p->atLimit (p->layers[(std::size_t) layer]) ? " " + Panel::limitText() : juce::String()) : juce::String();
}

void keepRange (juce::Component& c, int layer, double from, double to)
{
    if (auto* p = panelOf (c); p != nullptr && layer >= 0 && layer < (int) p->layers.size())
    {
        p->layers[(std::size_t) layer].keep.emplace_back (from, to);
        p->shape();
    }
}

bool applyPanel (juce::Component& c, int timeoutMs)
{
    auto* p = panelOf (c);
    if (p == nullptr || ! p->ready() || ! p->anything())
        return false;
    p->commit();
    return waitUntil (*p, timeoutMs, [p] { return p->isDone; });
}
} // namespace lynx::ui::vocalaligndlg
