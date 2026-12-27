#include "ui/Toolbar.h"
#include "engine/SafeText.h"
#include "ui/KeyText.h" // round 190uv (issue #393)
#include "ui/FlMods.h" // (issue #393: FL's Ctrl role, ⌘ on a Mac, as the texts say)
#include "core/Discover.h" // (issue #588: the lit pin's cue)
#include "core/KnobWheel.h" // (issue #457)
#include "core/MixerRows.h"  // round 190so (widemeter::peakText)
#include "core/ViewExtras.h" // round 190so
#include "core/TreeListing.h" // round 191p (the RAM readout's process-tree listings)
#include "ui/WorkflowExtras.h"

#include <juce_dsp/juce_dsp.h>

#include "core/ClipLauncher.h"
#include "core/CountIn.h"
#include "core/Details190mv.h" // (round 190mv: Master pitch in Hz)
#include "core/LayoutStyle.h"
#include "core/LiveScaleControl.h" // (round 190oo, O-5)
#include "core/MarkerPlan.h"
#include "core/MeterGrid.h"
#include "core/SignatureEdit.h"
#include "core/Timecode.h"
#include "core/TempoMap.h"
#include "core/ValueMath.h" // (round 190mv: the phase nudge)
#include "ui/FrameTicker.h"
#include "ui/HintBar.h"
#include "ui/I18n.h"
#include "ui/Notices.h" // round 190wt
#include "ui/Icons.h"
#include "ui/PaintAB.h"
#include "ui/Theme.h"
#include "ui/TextCache.h"

namespace lynx::toolbar
{
namespace
{
// --- round 190iv: Live's control-bar boxes and BandLab's capsule text (shared by the fields below) ---
namespace live
{
const juce::Colour band { 0xff2a2a2a }, box { 0xff363636 }, boxHover { 0xff464646 }, text { 0xffb5b5b5 }, lit { 0xffffad56 }, onLit { 0xff070707 };
// the count-in in the position field (Live 12 manual 19.6 "in blue"): filmed in Live 12.4 (round 190ld, details2_190ld
// shots/ref/live-countin-*.png) the whole field turns #03c3d5 with the count in Live's #070707 ink (190kn guessed blue text)
const juce::Colour countIn { 0xff03c3d5 };
}
void paintLiveBox (juce::Graphics& g, juce::Rectangle<int> r, bool hover, bool lit = false)
{
    g.setColour (lit ? live::lit : hover ? live::boxHover : live::box);
    g.fillRect (r);
}
void paintLiveText (juce::Graphics& g, const juce::String& t, juce::Rectangle<int> r, bool lit = false,
                    juce::Justification j = juce::Justification::centred)
{
    g.setColour (lit ? live::onLit : live::text);
    g.setFont (theme::font (theme::type::caption));
    g.drawFittedText (t, r.reduced (3, 0), j, 1, 1.0f);
}
// a small "▾" at the right of a box
void paintLiveArrow (juce::Graphics& g, juce::Rectangle<int> r, juce::Colour c)
{
    const auto a = r.toFloat().removeFromRight (10.0f).withSizeKeepingCentre (6.0f, 3.5f);
    juce::Path tri;
    tri.addTriangle (a.getX(), a.getY(), a.getRight(), a.getY(), a.getCentreX(), a.getBottom());
    g.setColour (c);
    g.fillPath (tri);
}
// the hover wash of a capsule segment (the capsule's fill is drawn behind by the main window)
void paintCapsuleHover (juce::Graphics& g, juce::Rectangle<int> r, bool hover, bool roundRight = false)
{
    if (hover)
    {
        const auto f = r.toFloat();
        const auto radius = f.getHeight() / 2.0f;
        juce::Path p;
        p.addRoundedRectangle (f.getX(), f.getY(), f.getWidth(), f.getHeight(), radius, radius, false, roundRight, false, roundRight);
        g.setColour (theme::colour::bg5);
        g.fillPath (p);
    }
}
// Round 190jo (design190ia FM-6, details190if DF-18): FL's time panel in B:S:T, "1:01:00" = bar 1, step 01, tick 00. The
// steps are the sixteenths of the bar (01-16 in 4/4, with the Playlist's time signatures in Song mode) and the ticks are
// FL's at its default 96 PPQ: 24 per step (00-23).
// (issue #504, round 193d: in Pattern mode the pattern's own time signatures count, as FL; without any the project's)
Bar barAtPosition (const Song& song, double ticks)
{
    if (song.mode == PlayMode::song || song.patterns.empty())
        return song.barAt ((std::int64_t) ticks);
    return metergrid::barAt (song.activePattern().markers, song.meter(), (std::int64_t) ticks);
}
metergrid::Section sectionAtPosition (const Song& song, double ticks)
{
    if (song.mode == PlayMode::song || song.patterns.empty())
        return metergrid::sectionAt (song, (std::int64_t) ticks);
    return metergrid::sectionAt (song, song.activePattern(), (std::int64_t) ticks);
}
juce::String barStepTick (const Song& song, double ticks)
{
    const auto bar = barAtPosition (song, ticks);
    const auto intoBar = juce::jmax (0.0, ticks - (double) bar.tick);
    const auto step = (int) (intoBar / ticksPerStep) + 1;
    constexpr int flTicksPerStep = 24; // (FL: 96 PPQ / 4 steps a beat)
    const auto tick = juce::jlimit (0, flTicksPerStep - 1, (int) (std::fmod (intoBar, (double) ticksPerStep) * flTicksPerStep / ticksPerStep));
    return juce::String::formatted ("%d:%02d:%02d", bar.number, step, tick);
}

juce::String barBeatStep (const Song& song, double ticks)
{
    // (round 190fg: beats of the meter in force, eighths in 6/8; the steps are sixteenths into the beat)
    const auto bar = barAtPosition (song, ticks);
    const auto intoBar = juce::jmax (0.0, ticks - (double) bar.tick);
    const auto beat = (int) (intoBar / (double) bar.beat) + 1;
    const auto step = (int) (std::fmod (intoBar, (double) bar.beat) / ticksPerStep) + 1;
    return juce::String::formatted ("%d : %d : %d", bar.number, beat, step);
}

double loopLength (const Song& song)
{
    if (song.patterns.empty())
        return 1.0;

    const auto length = song.mode == PlayMode::song
                            ? song.songLength()
                            : song.patterns[(std::size_t) juce::jlimit (0, (int) song.patterns.size() - 1, song.currentPattern)].effectiveLength (song.meter());
    return (double) juce::jmax<std::int64_t> (1, length);
}

double playheadTicks (AudioEngine& engine)
{
    if (engine.getSong().mode == PlayMode::song)
        return engine.songPlayheadTicks(); // (counts on past the song's end while a take records, like FL)
    return std::fmod (juce::jmax (0.0, engine.getTransport().positionTicks.load()), (double) engine.patternPassTicks()); // (round 192e: past the pattern's end under a longer range)
}

juce::String centsText (double cents)
{
    const auto c = juce::roundToInt (cents);
    return (c > 0 ? "+" : "") + juce::String (c) + " " + tr ("cents");
}
} // namespace

// --- song position -------------------------------------------------------------------------------

SongPositionBar::SongPositionBar (AudioEngine& e) : engine (e)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

double SongPositionBar::length() const
{
    const auto& song = engine.getSong();
    const auto publish = engine.getPublishCount(), open = engine.getOpenCount();
    if (publish != lengthPublish || open != lengthOpen || (int) song.mode != lengthMode || song.currentPattern != lengthPattern)
    {
        lengthKept = loopLength (song);
        lengthPublish = publish, lengthOpen = open, lengthMode = (int) song.mode, lengthPattern = song.currentPattern;
    }
    return lengthKept;
}
double SongPositionBar::position() const { return playheadTicks (engine); }

juce::Rectangle<float> SongPositionBar::track() const
{
    return getLocalBounds().toFloat().reduced (5.0f, 0.0f).withSizeKeepingCentre ((float) getWidth() - 10.0f, 4.0f);
}

void SongPositionBar::update()
{
    const auto fraction = position() / length();

    if (const auto range = patternrange::pack (engine.patternRange()); range != shownRange)
    {
        shownRange = range;
        repaint();
    }
    if (std::abs (fraction - shownFraction) * getWidth() >= 0.5)
    {
        shownFraction = fraction;
        repaint();
    }
}

void SongPositionBar::paint (juce::Graphics& g)
{
    using namespace theme;
    const auto t = track();
    const auto& song = engine.getSong();
    const auto active = dragging || isMouseOver();

    g.setColour (colour::bg0);
    g.fillRoundedRectangle (t.expanded (0.0f, 1.0f), 2.5f);

    // the Playlist loop (Song mode); Pattern mode: the Piano roll's time selection, which plays (round 192e)
    const auto range = song.mode == PlayMode::song ? patternrange::Range { song.loopStart, song.loopEnd } : engine.patternRange();
    if (song.mode == PlayMode::song ? song.hasLoop() : range.active())
    {
        const auto x0 = t.getX() + t.getWidth() * (float) juce::jmin (1.0, (double) range.from / length());
        const auto x1 = t.getX() + t.getWidth() * (float) juce::jmin (1.0, (double) range.to / length());
        g.setColour (colour::info.withAlpha (0.35f));
        g.fillRect (juce::Rectangle<float> (x0, t.getY() - 1.0f, juce::jmax (1.0f, x1 - x0), t.getHeight() + 2.0f));
    }

    const auto fraction = (float) juce::jlimit (0.0, 1.0, position() / length());
    const auto x = t.getX() + t.getWidth() * fraction;
    g.setColour (engine.getTransport().playing.load() ? colour::accent : colour::accent.withMultipliedSaturation (0.55f).withMultipliedBrightness (0.8f));
    g.fillRoundedRectangle (t.withRight (juce::jmax (t.getX() + 1.0f, x)), 2.0f);

    const auto radius = active ? 5.0f : 3.5f;
    g.setColour (active ? colour::textPrimary : colour::textSecondary);
    g.fillEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre ({ x, t.getCentreY() }));
}

void SongPositionBar::seekTo (int x)
{
    const auto t = track();
    const auto fraction = juce::jlimit (0.0, 1.0, (double) ((float) x - t.getX()) / juce::jmax (1.0f, t.getWidth()));
    auto ticks = fraction * length();

    if (! juce::ModifierKeys::currentModifiers.isAltDown()) // Alt: no snap (as everywhere)
        ticks = std::round (ticks / ticksPerStep) * ticksPerStep;

    engine.seek (juce::jlimit (0.0, length() - 1.0, ticks));
    update();
    repaint();
}

void SongPositionBar::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isLeftButtonDown())
        return;

    dragging = true;
    seekTo (e.x);
}

void SongPositionBar::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging)
        seekTo (e.x);
}

void SongPositionBar::mouseUp (const juce::MouseEvent&)
{
    dragging = false;
    repaint();
}

void SongPositionBar::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    const auto delta = std::abs (wheel.deltaY) >= std::abs (wheel.deltaX) ? wheel.deltaY : -wheel.deltaX;

    if (delta == 0.0f)
        return;

    const auto bar = (double) engine.getSong().barTicks();
    const auto current = std::round (position() / bar) * bar;
    engine.seek (juce::jlimit (0.0, juce::jmax (0.0, length() - bar), current + (delta > 0.0f ? -bar : bar) * (wheel.isReversed ? -1.0 : 1.0)));
    update();
}

ui::Hint SongPositionBar::hintAt (juce::Point<int>)
{
    const auto& song = engine.getSong();
    ui::Hint h;
    h.text = (song.mode == PlayMode::song ? tr ("Song position") : tr ("Pattern position"))
             + ": " + tr ("[LMB] click or drag to move the playhead  [Wheel] one bar  [Alt] no snap");
    const auto ownBars = song.mode == PlayMode::pattern && ! song.patterns.empty() && metergrid::changes (song.activePattern().markers); // (issue #504)
    const auto bars = ownBars ? barAtPosition (song, juce::jmax (0.0, length() - 1.0)).number : juce::jmax (1, juce::roundToInt (length() / ((double) song.barTicks())));
    h.value = tr ("Bar {0} of {1}", { barBeatStep (song, position()).upToFirstOccurrenceOf (" ", false, false), juce::String (bars) });
    return h;
}

// --- time display --------------------------------------------------------------------------------

namespace
{
// Round 190gr: Song::secondsForTicks sums the song's tempo from tick 0 at every call (with a tempo automation: one tempo
// lookup, a walk over the clips, per 16th), and the time display asks for it at every timer tick and paint while the song
// plays. The sum of the whole 16ths is kept and continued from where it stopped: the same additions in the same order,
// so the same seconds to the last bit. Message thread.
double secondsForTicksCached (const Song& song, std::uint64_t stamp, std::int64_t ticks)
{
    if (! tempomap::active (song) || ! ui::paintCache())
        return song.secondsForTicks (ticks);
    struct Sum
    {
        std::uint64_t stamp = 0;
        double bpm = 0.0;
        int mode = -1, pattern = -1;
        std::int64_t whole = 0; // ticks summed (whole 16ths)
        double seconds = 0.0;
        // round 190rd (perf 9): the playlist's tempo clips only (tempomap::tempoClips; tempoAtIn over them is tempoAt):
        // after an edit the sum starts again from 0, and each 16th's lookup walked every clip of the song (Thief: ~800
        // 16ths x ~500 clips at each edit while it plays, the message thread's top function in --uiperf's edit steps)
        const Song* song = nullptr;
        std::vector<const Clip*> clips;
    };
    static Sum sum;
    if (sum.stamp != stamp || sum.bpm != song.bpm || sum.mode != (int) song.mode || sum.pattern != song.currentPattern || ticks < sum.whole
        || sum.song != &song)
        sum = { stamp, song.bpm, (int) song.mode, song.currentPattern, 0, 0.0, &song, tempomap::tempoClips (song) };
    const auto tempo = [&song] (double tick) { return tempomap::tempoAtIn (song, sum.clips, tick); };
    constexpr std::int64_t step = ticksPerStep;
    for (; sum.whole + step <= ticks; sum.whole += step)
        sum.seconds += (double) step * 60.0 / (std::max (1.0, tempo ((double) sum.whole)) * ppq);
    auto seconds = sum.seconds;
    if (const auto rest = ticks - sum.whole; rest > 0)
        seconds += (double) rest * 60.0 / (std::max (1.0, tempo ((double) sum.whole)) * ppq);
    return seconds;
}
} // namespace

juce::String TimeDisplay::text() const
{
    return textFor (mode);
}

// round 190so: the readout in mode `m` (the main display's own, or the second readout's, #343)
juce::String TimeDisplay::textFor (Mode m) const
{
    const auto& song = engine.getSong();
    // FL's count-in (round 190jd, live check 190iw Q7): "REC IN 4" ... "REC IN 1", one per beat, before the position
    // (the Pattern layout's FL look; the Clip-launch and Simple layouts keep showing the position)
    if (layoutstyle::current() == layoutstyle::Style::pattern)
        if (const auto left = countin::beatsLeft (engine.getTransport().countIn.load(), sectionAtPosition (song, playheadTicks (engine)).unit, ppq); left > 0)
            return tr ("REC IN {0}", { juce::String (left) });

    // round 190kn (DL-44, Live 12 manual 19.6): Live's Arrangement Position field shows the count-in "in blue as
    // bars-beats-sixteenths", from -bars.1.1 up to 1.1.1 (the Clip-launch control bar)
    if (look == toolbarlayout::Look::live && engine.isCountingIn())
    {
        const auto s = sectionAtPosition (song, playheadTicks (engine));
        if (const auto p = countin::livePosition (engine.getTransport().countIn.load(), s.beats, s.unit, ppq); p.bar < 0)
            return juce::String (p.bar) + " : " + juce::String (p.beat) + " : " + juce::String (p.sixteenth);
    }

    const auto ticks = playheadTicks (engine);

    // round 190jj (Simple, capture190ji §1d): BandLab shows its count-in only as negative time counting up to zero
    // ("-00:01.7" … "-00:00.2"), in minutes : seconds : hundredths whatever the display's mode
    if (look == toolbarlayout::Look::simple && engine.isCountingIn())
    {
        const auto left = juce::jmax (0.0, engine.getTransport().countIn.load()) * 60.0 / (juce::jmax (1.0, song.bpm) * ppq);
        const auto whole = (int) left;
        return juce::String::formatted ("-%d : %02d : %02d", whole / 60, whole % 60, juce::jmin (99, (int) ((left - whole) * 100.0)));
    }

    const auto fl = look == toolbarlayout::Look::fl;
    if (m == Mode::bars && fl)
        return barStepTick (song, ticks);
    if (m == Mode::bars || m == Mode::beats)
        return barBeatStep (song, ticks);

    const auto seconds = secondsForTicksCached (song, engine.getSongStamp(), (std::int64_t) ticks);
    if (m == Mode::smpte)
        return juce::String (timecode::format (seconds, smpteRate));
    const auto whole = (int) seconds;
    // (round 190jo FM-6: FL's "M:S:CS" without the spaces in the Pattern toolbar)
    return juce::String::formatted (fl ? "%d:%02d:%02d" : "%d : %02d : %02d", whole / 60, whole % 60, (int) ((seconds - whole) * 100.0));
}

void TimeDisplay::update()
{
    // (round 190jj: the Simple capsule's time is red while a take records or counts in)
    const auto nowRed = look == toolbarlayout::Look::simple && engine.isRecording()
                        && (engine.getTransport().playing.load() || engine.isCountingIn());
    // (round 190jo, perf: FL's B:S:T ticks run 24 to a step, at the timer's rate; a change of the ticks alone repaints at
    // most every 100 ms, as often as bar : beat : step changed at 150 BPM; a new step or bar shows at once)
    const auto t = text();
    const auto now = juce::Time::getMillisecondCounter();
    const auto ticksOnly = look == toolbarlayout::Look::fl && mode == Mode::bars && t.length() == shown.length() && t.length() > 3
                           && t.dropLastCharacters (2) == shown.dropLastCharacters (2);
    if ((t != shown && ! (ticksOnly && now - shownAt < 100u)) || nowRed != red)
    {
        shown = t;
        shownAt = now;
        red = nowRed;
        repaint();
    }
    // (round 190gl) the reference DAW's position display with Link: a progress bar of the session through the quantum
    // while the transport is stopped or waits to start (another peer connected); Play starts when it is full
    const auto& link = engine.getLink();
    const auto progress = link.isEnabled() ? link.startProgress() : -1.0;
    if (std::abs (progress - linkProgress) > 0.004 || (progress < 0.0) != (linkProgress < 0.0))
    {
        linkProgress = progress;
        repaint();
    }
}

void TimeDisplay::setLook (toolbarlayout::Look l)
{
    if (l != look)
    {
        look = l;
        shown = {}; // (round 190jo: the Pattern toolbar's B:S:T reads differently from the other looks' bar : beat : step)
        repaint();
    }
}

// round 190iv: BandLab's time segment (the last segment of the transport capsule, 15 px digits) and Live's position box
// ("1. 1. 1": bar, beat, sixteenth with Live's dotted separators)
void TimeDisplay::paintLook (juce::Graphics& g)
{
    using namespace theme;
    const auto area = getLocalBounds();
    const auto readout = shown.isEmpty() ? text() : shown;
    if (look == toolbarlayout::Look::live)
    {
        paintLiveBox (g, area, false);
        if (linkProgress >= 0.0)
        {
            g.setColour (live::lit.withAlpha (0.45f));
            g.fillRect (area.withWidth (juce::roundToInt (area.getWidth() * juce::jlimit (0.0, 1.0, linkProgress))));
        }
        const auto countingIn = engine.isCountingIn() && readout.startsWith ("-");
        if (countingIn) // (round 190kn: Live's count-in, always as bars. beats. sixteenths; round 190ld: Live 12.4's colours)
        {
            g.setColour (live::countIn);
            g.fillRect (area);
            g.setColour (live::onLit);
            g.setFont (theme::font (theme::type::caption));
            g.drawFittedText (readout.replace (" : ", ". "), area.withTrimmedRight (4).reduced (3, 0), juce::Justification::centredRight, 1, 1.0f);
            return;
        }
        paintLiveText (g, mode == Mode::bars ? readout.replace (" : ", ". ") : readout.replace (" ", ""), area.withTrimmedRight (4), false,
                       juce::Justification::centredRight);
        return;
    }
    paintCapsuleHover (g, area, isMouseOver(), true); // (the transport capsule's last segment)
    if (linkProgress >= 0.0)
    {
        g.setColour (colour::accent.withAlpha (theme::alpha::half));
        g.fillRect (area.withWidth (juce::roundToInt (area.getWidth() * juce::jlimit (0.0, 1.0, linkProgress))));
    }
    auto f = monoFont (15.0f);
    for (int i = 0; i < 8 && textcache::stringWidth (f, readout) > (float) area.getWidth() - 10.0f; ++i)
        f = f.withHeight (f.getHeight() * 0.92f);
    g.setFont (f);
    g.setColour (red ? colour::record : colour::textPrimary);
    g.drawText (readout, area, juce::Justification::centred, false);
}

void TimeDisplay::paint (juce::Graphics& g)
{
    using namespace theme;
    if (look != toolbarlayout::Look::fl)
    {
        paintLook (g);
        return;
    }
    const auto area = getLocalBounds();
    g.setColour (colour::bg1);
    g.fillRoundedRectangle (area.toFloat(), radius::md);
    if (linkProgress >= 0.0) // (round 190gl) the Link session's progress bar, filled from the left
    {
        g.saveState();
        g.reduceClipRegion (area.withWidth (juce::roundToInt (area.getWidth() * juce::jlimit (0.0, 1.0, linkProgress))));
        g.setColour (colour::accent.withAlpha (theme::alpha::half));
        g.fillRoundedRectangle (area.toFloat(), radius::md);
        g.restoreState();
    }

    if (isMouseOver())
    {
        g.setColour (colour::borderStrong);
        g.drawRoundedRectangle (area.toFloat().reduced (0.5f), radius::md, 1.0f);
    }

    g.setColour (colour::textPrimary);
    // round 170e3: the song position is the toolbar's centre (FL users look there first): a larger readout
    const auto readout = shown.isEmpty() ? text() : shown;
    // round 190jo (design190ia FM-6): FL's digits are 26 px tall (cap) in its 33 px panel; LYNX's cap 12 becomes cap 20
    // (font 40 in the 46 px box) with FL's mode caption at the top right ("B:S:T", "M:S:CS") instead of the line under it
    if (mode != Mode::beats)
    {
        auto big = monoFont (juce::jmin (40.0f, (float) area.getHeight() * 0.87f));
        const auto caption = mode == Mode::clock ? juce::String ("M:S:CS") : mode == Mode::smpte ? "SMPTE " + juce::String (timecode::rates[smpteRate].name)
                                                                                                 : juce::String ("B:S:T");
        const auto captionFont = font (px (9.0f), true);
        const auto key = Fit { readout.length(), area.getWidth(), area.getHeight(), (int) mode * 64 + smpteRate, (float) theme::textSize() };
        if (key.length != fit.length || key.width != fit.width || key.height != fit.height || key.mode != fit.mode || key.scale != fit.scale)
        {
            fit = key;
            fit.caption = textcache::stringWidth (captionFont, caption);
            // round 190qg: a short display (FL's one-row toolbar) keeps the caption's corner free of digits
            const auto room = (float) area.getWidth() - 8.0f - (area.getHeight() < 36 ? fit.caption + 6.0f : 0.0f);
            for (int i = 0; i < 16 && textcache::stringWidth (big, readout) > room; ++i)
                big = big.withHeight (big.getHeight() * 0.94f);
            fit.digits = big.getHeight();
        }
        big = big.withHeight (fit.digits);
        const auto captionWidth = fit.caption;
        g.setFont (big);
        g.drawText (readout, (area.getHeight() < 36 ? area.withTrimmedRight ((int) std::ceil (captionWidth) + 6) : area).withTrimmedTop (2),
                    juce::Justification::centred, false);
        g.setColour (colour::textSecondary);
        g.setFont (captionFont);
        g.drawText (caption, area.withTrimmedRight (4).withTrimmedTop (2).withHeight (10).withLeft (area.getRight() - 4 - (int) std::ceil (captionWidth) - 1),
                    juce::Justification::topRight, false);
        return;
    }
    auto readoutFont = monoFont (juce::jmin (26.0f, (float) area.getHeight() * 0.52f));
    // a narrow display (the compact toolbar) shrinks the digits instead of cutting them off
    for (int i = 0; i < 12 && textcache::stringWidth (readoutFont, readout) > (float) area.getWidth() - 8.0f; ++i)
        readoutFont = readoutFont.withHeight (readoutFont.getHeight() * 0.92f);
    g.setFont (readoutFont);
    g.drawText (readout, area.withTrimmedBottom (11), juce::Justification::centred, false);
    g.setColour (colour::textDisabled);
    // (fitted: a translation or a larger Text size (issue #189) sets the label smaller, as the digits above, instead of
    // cutting it off; issue #379, round 190ul: smaller letters, no longer narrower ones)
    const auto label = mode == Mode::clock   ? tr ("MIN : SEC : CS")
                       : mode == Mode::smpte ? "SMPTE " + juce::String (timecode::rates[smpteRate].name)
                                             : tr ("BAR : BEAT : STEP");
    const auto labelArea = area.withTrimmedTop (area.getHeight() - 14).withTrimmedBottom (2).reduced (2, 0);
    auto labelFont = font (type::caption - 1.0f);
    for (int i = 0; i < 6 && labelFont.getHeight() > 7.0f && textcache::stringWidth (labelFont, label) > (float) labelArea.getWidth(); ++i)
        labelFont = labelFont.withHeight (juce::jmax (7.0f, labelFont.getHeight() * 0.92f));
    g.setFont (labelFont);
    g.drawFittedText (label, labelArea, juce::Justification::centred, 1, 1.0f);
}

void TimeDisplay::mouseUp (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition()))
        return;
    if (e.mods.isPopupMenu())
    {
        showMenu();
        return;
    }

    mode = mode == Mode::bars || mode == Mode::beats ? Mode::clock : mode == Mode::clock ? Mode::smpte : Mode::bars;
    shown = {};
    update();
    repaint();
}

void TimeDisplay::showMenu()
{
    buildMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
}

juce::PopupMenu TimeDisplay::buildMenu() // (round 190ta: built apart for --rea190tatest's pictures)
{
    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("Mode"));
    auto set = [this] (Mode m, int rate) {
        mode = m;
        if (rate >= 0)
            smpteRate = rate;
        shown = {};
        update();
        repaint();
    };
    if (look == toolbarlayout::Look::fl) // (round 190jo: FL's B:S:T first, LYNX's bar : beat : step kept)
    {
        menu.addItem (tr ("Bar : Step : Tick"), true, mode == Mode::bars, [set] { set (Mode::bars, -1); });
        menu.addItem (tr ("Bar : Beat : Step"), true, mode == Mode::beats, [set] { set (Mode::beats, -1); });
    }
    else
        menu.addItem (tr ("Bar : Beat : Step"), true, mode == Mode::bars || mode == Mode::beats, [set] { set (Mode::bars, -1); });
    menu.addItem (tr ("Minute : Second : Centisecond"), true, mode == Mode::clock, [set] { set (Mode::clock, -1); });
    for (int i = 0; i < timecode::rateCount; ++i)
        menu.addItem (juce::String (timecode::menuLabel (i)), true, mode == Mode::smpte && smpteRate == i, [set, i] { set (Mode::smpte, i); }); // (round 190ta: FL's words)
    if (look == toolbarlayout::Look::fl) // round 190so (issue #343, LYNX extra): REAPER's "Secondary time unit"
        menu.addSubMenu (tr ("Secondary time unit (LYNX)"), secondaryUnitMenu());
    return menu;
}

juce::PopupMenu TimeDisplay::secondaryUnitMenu()
{
    using toolbarextras::Secondary;
    juce::PopupMenu sub;
    const auto pick = [] (Secondary unit) {
        if (unit == Secondary::none)
        {
            workflowextras::setExtra ("toolbar.secondaryTime", false);
            return;
        }
        toolbarextras::secondaryUnit = unit;
        if (! toolbarextras::secondaryTime)
            workflowextras::setExtra ("toolbar.secondaryTime", true);
        else if (workflowextras::onChanged)
            workflowextras::onChanged(); // (saved; the readout shows the new unit)
    };
    const auto on = toolbarextras::secondaryTime;
    sub.addItem (tr ("None"), true, ! on, [pick] { pick (Secondary::none); });
    sub.addItem (tr ("The other unit (time with bars, bars with time)"), true, on && toolbarextras::secondaryUnit == Secondary::automatic, [pick] { pick (Secondary::automatic); });
    sub.addItem (tr ("Bar : step : tick"), true, on && toolbarextras::secondaryUnit == Secondary::bars, [pick] { pick (Secondary::bars); });
    sub.addItem (tr ("Minutes : seconds : hundredths"), true, on && toolbarextras::secondaryUnit == Secondary::clock, [pick] { pick (Secondary::clock); });
    sub.addItem (tr ("SMPTE time code"), true, on && toolbarextras::secondaryUnit == Secondary::smpte, [pick] { pick (Secondary::smpte); });
    sub.addItem (tr ("Bar : beat : step"), true, on && toolbarextras::secondaryUnit == Secondary::beats, [pick] { pick (Secondary::beats); });
    return sub;
}

// --- round 190so (issue #343): the second time readout ---------------------------------------------------------------
TimeDisplay::Mode SecondaryTime::modeNow() const
{
    using toolbarextras::Secondary;
    switch (toolbarextras::resolve (toolbarextras::secondaryUnit, main.showsTime()))
    {
        case Secondary::clock: return TimeDisplay::Mode::clock;
        case Secondary::smpte: return TimeDisplay::Mode::smpte;
        case Secondary::beats: return TimeDisplay::Mode::beats;
        case Secondary::bars:
        case Secondary::automatic:
        case Secondary::none: break;
    }
    return TimeDisplay::Mode::bars;
}

void SecondaryTime::update()
{
    if (! isShowing())
        return;
    // (as the main display: the ticks alone repaint at most every 100 ms)
    const auto m = modeNow();
    const auto t = main.textFor (m);
    const auto now = juce::Time::getMillisecondCounter();
    const auto ticksOnly = m == TimeDisplay::Mode::bars && t.length() == shown.length() && t.length() > 3 && t.dropLastCharacters (2) == shown.dropLastCharacters (2);
    if (t != shown && ! (ticksOnly && now - shownAt < 100u))
    {
        shown = t;
        shownAt = now;
        repaint();
    }
}

void SecondaryTime::paint (juce::Graphics& g)
{
    using namespace theme;
    const auto area = getLocalBounds();
    g.setColour (colour::bg1);
    g.fillRoundedRectangle (area.toFloat(), radius::md);
    if (isMouseOver())
    {
        g.setColour (colour::borderStrong);
        g.drawRoundedRectangle (area.toFloat().reduced (0.5f), radius::md, 1.0f);
    }
    const auto m = modeNow();
    const auto caption = m == TimeDisplay::Mode::clock ? juce::String ("M:S:CS") : m == TimeDisplay::Mode::smpte ? juce::String ("SMPTE")
                         : m == TimeDisplay::Mode::beats ? juce::String ("BAR:BEAT:STEP") : juce::String ("B:S:T");
    g.setColour (colour::textSecondary);
    g.setFont (font (px (8.0f), true));
    g.drawText (caption, area.reduced (6, 0).withTrimmedTop (2).withHeight (10), juce::Justification::topLeft, false);
    const auto readout = shown.isEmpty() ? main.textFor (m) : shown;
    auto f = monoFont (juce::jmin (20.0f, (float) area.getHeight() * 0.5f));
    for (int i = 0; i < 12 && textcache::stringWidth (f, readout) > (float) area.getWidth() - 10.0f; ++i)
        f = f.withHeight (f.getHeight() * 0.92f);
    g.setColour (colour::textPrimary);
    g.setFont (f);
    g.drawText (readout, area.withTrimmedTop (10), juce::Justification::centred, false);
}

void SecondaryTime::mouseUp (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition()))
        return;
    if (e.mods.isPopupMenu())
    {
        main.secondaryUnitMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
        return;
    }
    // a click: the next unit (time, bars, SMPTE), as the main display's click
    using toolbarextras::Secondary;
    const auto m = modeNow();
    toolbarextras::secondaryUnit = m == TimeDisplay::Mode::clock ? Secondary::smpte : m == TimeDisplay::Mode::smpte ? Secondary::bars : Secondary::clock;
    shown = {};
    update();
    repaint();
    if (workflowextras::onChanged)
        workflowextras::onChanged();
}

ui::Hint SecondaryTime::hintAt (juce::Point<int>)
{
    ui::Hint h;
    h.text = tr ("Second time readout (LYNX)") + "  " + tr ("[LMB] next unit  [RMB] secondary time unit");
    h.value = main.textFor (modeNow());
    return h;
}

ui::Hint TimeDisplay::hintAt (juce::Point<int>)
{
    ui::Hint h;
    h.text = (mode == Mode::clock   ? tr ("Time: minutes : seconds : hundredths")
              : mode == Mode::smpte ? tr ("Time: SMPTE time code (hours : minutes : seconds : frames)")
              : mode == Mode::bars && look == toolbarlayout::Look::fl ? tr ("Time: bar : step : tick")
                                    : tr ("Time: bar : beat : step"))
             + "  " + tr ("[LMB] next mode (bars, minutes, SMPTE)  [RMB] mode and frame rate");
    h.value = text();
    return h;
}

// --- master volume and pitch ---------------------------------------------------------------------

MasterKnob::MasterKnob (AudioEngine& e, Kind k) : engine (e), kind (k)
{
    setRepaintsOnMouseActivity (true);
}

bool MasterKnob::available() const
{
    return kind == Kind::pitch || monitor() || ! engine.getSong().mixer.empty();
}

double MasterKnob::value() const
{
    const auto& song = engine.getSong();

    if (kind == Kind::pitch)
        return song.masterPitch;
    if (monitor())
        return song.mainVolume;

    return song.mixer.empty() ? (double) unityFader : (double) song.mixer.front().volume;
}

void MasterKnob::setValue (double v)
{
    const auto s = spec();
    v = juce::jlimit (s.minimum, s.maximum, v);

    if (! available() || std::abs (v - value()) < 1e-9)
        return;

    if (kind == Kind::pitch)
        engine.editSong ([v] (Song& song) { song.masterPitch = (float) v; });
    else if (monitor())
        engine.setMainVolume ((float) v);
    else
        engine.editLevels ([v] (Song& song) {
            if (! song.mixer.empty())
                song.mixer.front().volume = (float) v;
        });

    update();
}

ui::ValueSpec MasterKnob::spec() const
{
    if (kind == Kind::volume && monitor())
        return ui::faderSpec (tr ("Main volume"), unityFader); // (round 190oa, DF-21: no automation target, as FL's)
    if (kind == Kind::volume)
    {
        auto s = ui::faderSpec (tr ("Master volume"), unityFader);
        s.target = AutomationTarget { AutomationTargetKind::mixerVolume, 0 };
        return s;
    }

    ui::ValueSpec s;
    s.name = tr ("Master pitch");
    s.minimum = -1200.0;
    s.maximum = 1200.0;
    s.defaultValue = 0.0;
    s.pixelsForRange = 360.0;
    s.toText = [] (double v) { return centsText (v); };
    s.fromText = [] (const juce::String& t) -> std::optional<double> {
        const auto number = t.retainCharacters ("+-0123456789.");
        if (number.isEmpty())
            return std::nullopt;
        return number.getDoubleValue();
    };
    // FL's Master pitch › "Type in value..." (round 190mv, DF-22; capture 190mv A6: a box "Master pitch (Hz)" showing 440):
    // the tuning of A in Hz, 440 = no shift; LYNX's range ±1200 cents = 220…880 Hz
    auto hz = std::make_shared<ui::ValueSpec>();
    hz->name = tr ("Master pitch (Hz)");
    hz->minimum = 220.0;
    hz->maximum = 880.0;
    hz->defaultValue = 440.0;
    hz->toText = [] (double v) { return std::abs (v - std::round (v)) < 0.005 ? juce::String ((int) std::round (v)) : juce::String (v, 2); };
    hz->fromText = [] (const juce::String& t) -> std::optional<double> {
        const auto number = t.retainCharacters ("0123456789.");
        if (number.isEmpty() || number.getDoubleValue() <= 0.0)
            return std::nullopt;
        return juce::jlimit (220.0, 880.0, number.getDoubleValue());
    };
    s.typeInSpec = hz;
    s.toTypeIn = [] (double cents) { return masterpitch::hzOfCents (cents); };
    s.fromTypeIn = [] (double hzValue) { return masterpitch::centsOfHz (hzValue); };
    return s;
}

void MasterKnob::update()
{
    if (const auto v = value(); v != shown)
    {
        shown = v;
        repaint();
    }
}

void MasterKnob::setLook (toolbarlayout::Look l)
{
    if (l == look)
        return;
    look = l;
    meter = {};
    meterPixels = { -1, -1 };
    meterMs = -1.0;
    repaint();
}

juce::Rectangle<float> MasterKnob::sliderRail() const
{
    auto area = getLocalBounds().toFloat();
    area.removeFromLeft (26.0f);  // the speaker
    area.removeFromRight (66.0f); // the value
    return area.withSizeKeepingCentre (area.getWidth(), 11.0f);
}

void MasterKnob::tickMeter (double nowMs)
{
    if (! isSlider() || ! isShowing())
    {
        meterMs = -1.0;
        return;
    }
    // (BandLab: ~0.6 s from full to the rest stub, no peak hold; a peak rises at once)
    const auto dt = meterMs < 0.0 ? 1.0 / 30.0 : juce::jlimit (0.0, 0.25, (nowMs - meterMs) / 1000.0);
    meterMs = nowMs;
    const auto rail = sliderRail();
    auto& meters = engine.getMeters();
    auto moved = false;
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto target = juce::jlimit (0.0f, 1.0f, faderPosition (meters.takeMasterBarPeak (ch)));
        auto& m = meter[(std::size_t) ch];
        m = target >= m ? target : juce::jmax (target, m - (float) (dt / 0.6));
        const auto px = juce::roundToInt (m * rail.getWidth());
        moved = moved || px != meterPixels[(std::size_t) ch];
        meterPixels[(std::size_t) ch] = px;
    }
    if (moved)
        repaint (rail.toNearestInt().expanded (1, 3)); // (the rail only; the thumb sits on it and is painted with it)
}

void MasterKnob::paintSlider (juce::Graphics& g)
{
    using namespace theme;
    const auto area = getLocalBounds().toFloat();
    const auto rail = sliderRail();
    const auto ink = available() ? (isMouseOver() || drag.isActive() || sliderDrag ? colour::textPrimary : colour::textSecondary) : colour::textDisabled;

    // the speaker (a LYNX vector: a box, a cone and two waves)
    {
        const auto s = juce::Rectangle<float> (area.getX() + 3.0f, area.getCentreY() - 8.0f, 16.0f, 16.0f);
        juce::Path body;
        body.startNewSubPath (s.getX() + 1.0f, s.getY() + 6.0f);
        body.lineTo (s.getX() + 4.0f, s.getY() + 6.0f);
        body.lineTo (s.getX() + 8.0f, s.getY() + 2.5f);
        body.lineTo (s.getX() + 8.0f, s.getBottom() - 2.5f);
        body.lineTo (s.getX() + 4.0f, s.getBottom() - 6.0f);
        body.lineTo (s.getX() + 1.0f, s.getBottom() - 6.0f);
        body.closeSubPath();
        juce::Path waves;
        waves.addCentredArc (s.getX() + 8.5f, s.getCentreY(), 3.5f, 3.5f, 0.0f, 0.75f, 2.39f, true);
        waves.addCentredArc (s.getX() + 8.5f, s.getCentreY(), 6.5f, 6.5f, 0.0f, 0.75f, 2.39f, true);
        g.setColour (ink);
        g.strokePath (body, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.strokePath (waves, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // the rail: two 4 px bars with a 3 px gap (BandLab's stereo master meter), the meter filled green to yellow along
    // the rail (#4baa69 at the left, #a9c423 at the slider's thumb), a short green stub at rest
    const auto value01 = (float) juce::jlimit (0.0, 1.0, value());
    const auto cx = rail.getX() + value01 * rail.getWidth();
    const juce::Colour railColour { 0xff2e3138 }, low { 0xff4baa69 }, high { 0xffa9c423 };
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto bar = juce::Rectangle<float> (rail.getX(), rail.getY() + (float) ch * 7.0f, rail.getWidth(), 4.0f);
        g.setColour (railColour);
        g.fillRoundedRectangle (bar, 2.0f);
        const auto w = juce::jmax (5.0f, meter[(std::size_t) ch] * rail.getWidth());
        juce::ColourGradient fill (low, rail.getX(), 0.0f, high, juce::jmax (rail.getX() + 8.0f, cx), 0.0f, false);
        g.setGradientFill (fill);
        g.fillRoundedRectangle (bar.withWidth (w), 2.0f);
    }
    // the thumb: a dark disc in a white ring on the value
    const auto thumb = juce::Rectangle<float> (16.0f, 16.0f).withCentre ({ cx, rail.getCentreY() });
    g.setColour (colour::bg2);
    g.fillEllipse (thumb);
    g.setColour (available() ? juce::Colours::white : colour::textDisabled);
    g.drawEllipse (thumb.reduced (1.0f), 2.0f);

    // the value ("+0.0 dB"), right of the rail
    g.setColour (ink == colour::textDisabled ? ink : colour::textPrimary);
    g.setFont (font (type::small, true));
    const auto db = juce::Decibels::gainToDecibels (faderGain (value01), -100.0f);
    juce::String text;
    if (! available())
        text = tr ("no mixer");
    else if (db <= -99.0f)
        text = "-inf dB";
    else
    {
        const auto r = std::round (db * 10.0f) / 10.0f;
        text = (r >= 0.0f ? "+" : "") + juce::String (r == 0.0f ? 0.0f : r, 1) + " dB";
    }
    g.drawText (text, area.withLeft (rail.getRight() + 10.0f), juce::Justification::centredLeft, false);
}

void MasterKnob::setFromRail (float x)
{
    const auto rail = sliderRail();
    setValue ((double) juce::jlimit (0.0f, 1.0f, (x - rail.getX()) / juce::jmax (1.0f, rail.getWidth())));
}

void MasterKnob::paint (juce::Graphics& g)
{
    using namespace theme;
    if (isSlider())
    {
        paintSlider (g);
        return;
    }
    auto area = getLocalBounds().toFloat();
    const auto s = spec();
    const auto v = value();
    const auto hover = isMouseOver() || drag.isActive();
    const auto value01 = (float) ((v - s.minimum) / (s.maximum - s.minimum));
    // round 170e3: on the toolbar's two rows the knob is big, its name and value under it
    if (area.getHeight() >= 48.0f)
    {
        const auto text = area.removeFromBottom (22.0f);
        const auto side = juce::jmin (area.getHeight(), area.getWidth());
        drawKnob (g, area.withSizeKeepingCentre (side, side), value01, kind == Kind::pitch,
                  available() ? colour::knobArc : colour::textDisabled, hover && available());
        g.setColour (colour::textSecondary); // (round 190oj: the caption was 3.98:1)
        g.setFont (font (type::caption - 1.0f, true));
        g.drawText (kind == Kind::volume ? tr ("MASTER") : tr ("PITCH"), text.withHeight (10.0f).translated (0.0f, 1.0f), juce::Justification::centred, true);
        g.setColour (drag.isActive() ? colour::textPrimary : colour::textSecondary);
        g.setFont (font (type::caption));
        g.drawText (available() ? s.text (v) : tr ("no mixer"), text.withTrimmedTop (11.0f), juce::Justification::centred, true);
        return;
    }
    const auto knob = area.removeFromLeft (juce::jmin (area.getHeight(), 26.0f));
    drawKnob (g, knob, value01, kind == Kind::pitch, available() ? colour::knobArc : colour::textDisabled, hover && available());

    area.removeFromLeft (5.0f);
    auto caption = area.removeFromTop (area.getHeight() / 2.0f);
    g.setColour (colour::textSecondary); // (round 190oj: the caption was 3.98:1)
    g.setFont (font (type::caption - 1.0f, true));
    g.drawText (kind == Kind::volume ? tr ("MASTER") : tr ("PITCH"), caption.withTrimmedTop (1.0f), juce::Justification::bottomLeft, true);
    g.setColour (drag.isActive() ? colour::textPrimary : colour::textSecondary);
    g.setFont (font (type::caption));
    g.drawText (available() ? s.text (v) : tr ("no mixer"), area, juce::Justification::topLeft, true);
}

void MasterKnob::mouseDown (const juce::MouseEvent& e)
{
    if (! available())
        return;

    if (e.mods.isPopupMenu())
    {
        ui::showValueMenu (*this, kind == Kind::volume && ! monitor() ? &engine : nullptr, spec(), value(), [this] (double v) { setValue (v); });
        return;
    }

    if (ui::isResetClick (e))
    {
        setValue (spec().defaultValue);
        return;
    }

    if (isSlider() && sliderRail().expanded (8.0f, 6.0f).contains (e.position)) // (round 190jj: BandLab's slider follows the mouse)
    {
        sliderDrag = true;
        setFromRail (e.position.x);
        repaint();
        return;
    }

    drag.begin (e, value());
    repaint();
}

void MasterKnob::mouseDrag (const juce::MouseEvent& e)
{
    if (sliderDrag)
    {
        setFromRail (e.position.x);
        return;
    }
    if (! drag.isActive())
        return;

    auto v = drag.update (e, spec());

    if (kind == Kind::pitch && ! e.mods.isShiftDown()) // semitone steps; Shift: free (as FL's master pitch)
        v = std::round (v / 100.0) * 100.0;

    setValue (v);
}

void MasterKnob::mouseUp (const juce::MouseEvent&)
{
    sliderDrag = false;
    drag.end();
    repaint();
}

void MasterKnob::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (available() && ! e.mods.isPopupMenu() && ! ui::isResetClick (e))
        ui::typeValue (*this, spec(), value(), [this] (double v) { setValue (v); });
}

void MasterKnob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! available())
        return;

    if (kind == Kind::pitch)
    {
        // issue #457 (round 190wc): Settings › "Mouse wheel on knobs and faders" (Ctrl then turns it by semitones)
        if (! ui::wheelTurnsKnobs (e))
            return juce::Component::mouseWheelMove (e, wheel);
        const auto delta = std::abs (wheel.deltaY) >= std::abs (wheel.deltaX) ? wheel.deltaY : -wheel.deltaX;
        const auto fine = flmods::ctrl (e.mods) && knobwheel::ctrlIsFine (knobwheel::mode());
        if (delta != 0.0f)
            setValue (value() + (delta > 0.0f ? 1.0 : -1.0) * (wheel.isReversed ? -1.0 : 1.0) * (fine ? 1.0 : 100.0));
        return;
    }

    if (const auto v = ui::wheelValue (value(), e, wheel, spec()))
        setValue (*v);
}

ui::Hint MasterKnob::hintAt (juce::Point<int>)
{
    if (! available())
        return { tr ("Master volume: this project has no mixer"), {}, false, false };

    const auto gesture = monitor() ? tr ("Main volume: what you hear, not in exports, not automatable (the Master insert's fader is in the Mixer)") + "  " + ui::valueGestures()
                         : kind == Kind::volume
                             ? tr ("level of everything you hear (the Master insert's fader)") + "  " + ui::valueGestures()
                             : tr ("tunes the built-in instruments  [LMB] drag (semitones)  [Shift] cents  [Wheel] semitone  [Ctrl][Wheel] cent  [Alt][LMB] reset  [RMB] menu");
    return ui::valueHint (spec(), value(), gesture);
}

// --- Live's phase nudge (round 190mv, DL-51) ----------------------------------------------------------------------

void PhaseNudge::paint (juce::Graphics& g)
{
    const auto box = getLocalBounds();
    if (held)
        g.fillAll (juce::Colour (0xffffc281)); // (capture 190mv B2: 255,194,129)
    else if (isMouseOver())
        g.fillAll (juce::Colour (0xff464646));
    g.setColour (held ? juce::Colours::black : juce::Colour (0xffb5b5b5));
    // four bars, the pair on the side it nudges to drawn heavier (Live's "||||" glyphs mirror each other)
    const auto h = (float) box.getHeight() * 0.62f, y = (float) box.getCentreY() - h * 0.5f;
    const float xs[] = { -5.0f, -2.0f, 1.0f, 4.0f };
    for (int i = 0; i < 4; ++i)
    {
        const auto heavy = faster ? i >= 2 : i < 2;
        g.fillRect (juce::Rectangle<float> ((float) box.getCentreX() + xs[i] - (heavy ? 0.5f : 0.0f), y, heavy ? 2.0f : 1.0f, h));
    }
}

void PhaseNudge::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isLeftButtonDown() || held)
        return;
    held = true;
    base = engine.getSong().bpm;
    const auto bpm = controls::nudgedTempo (base, faster);
    engine.editSong ([bpm] (Song& song) { song.bpm = bpm; }, false); // (outside the history: the tempo comes back)
    repaint();
}

void PhaseNudge::release()
{
    if (! held)
        return;
    held = false;
    const auto bpm = base;
    engine.editSong ([bpm] (Song& song) { song.bpm = bpm; }, false);
    repaint();
}

ui::Hint PhaseNudge::hintAt (juce::Point<int>)
{
    return { faster ? tr ("Phase Nudge Up: Temporarily increase song tempo to synchronize to external music.")
                    : tr ("Phase Nudge Down: Temporarily decrease song tempo to synchronize to external music."),
             {}, false, false };
}

// --- CPU, memory, polyphony ----------------------------------------------------------------------

void PerformanceMeter::setValues (double cpu01, std::int64_t memoryBytes, int polyphony)
{
    cpu = cpu01;
    cpuSmoothed = cpuSmoothed <= 0.0 ? cpu01 : cpuSmoothed * 0.8 + cpu01 * 0.2;
    memory = benchMemory > 0 ? benchMemory : memoryBytes;
    voices = polyphony;
    peakVoices = juce::jmax (peakVoices, polyphony);
    // FL's CPU graph (round 190kn): one point per update, the newest on the right
    std::rotate (cpuHistory.begin(), cpuHistory.begin() + 1, cpuHistory.end());
    cpuHistory.back() = (float) juce::jlimit (0.0, 1.0, cpu01);
    cpuHistoryCount = juce::jmin (historySize, cpuHistoryCount + 1);
    // repaint only when a pixel would change: the texts, the bar, or the graph's rows (an idle project's 1-3 % load
    // draws the same flat graph update after update)
    const auto graph = graphArea();
    const auto rows = juce::jmax (1.0f, graph.getHeight() - 1.0f);
    // (round 190xd, UBSan: the hash overflowed a signed 64-bit value on every update; unsigned arithmetic wraps by definition,
    // the same bits as before on every compiler LYNX uses)
    using U = std::uint64_t;
    auto sig = (U) (juce::int64) juce::roundToInt (cpuSmoothed * 100.0);
    sig = sig * 31u + (U) (juce::int64) juce::roundToInt (cpuSmoothed * (double) barBox().getWidth());
    sig = sig * 31u + (U) (juce::int64) (memory / (1024 * 1024));
    sig = sig * 31u + (U) (juce::int64) (secondView == framesPerSecond ? 100000 + fps : voices);
    sig = sig * 31u + (U) (juce::int64) juce::jmin (cpuHistoryCount, 2);
    for (std::size_t i = 0; i < cpuHistory.size(); ++i)
        sig = sig * 1000003u + (U) (juce::int64) std::round (cpuHistory[i] * rows) * 7u + (U) i;
    if ((juce::int64) sig != paintedSignature)
    {
        paintedSignature = (juce::int64) sig;
        repaint();
    }
}

void PerformanceMeter::setSplit (std::uint64_t liveNs, std::uint64_t aheadNs, std::uint64_t audioNs)
{
    if (audioNs > lastAudioNs && liveNs >= lastLiveNs && aheadNs >= lastAheadNs)
    {
        const auto span = (double) (audioNs - lastAudioNs);
        splitLive = (double) (liveNs - lastLiveNs) / span;
        splitAhead = (double) (aheadNs - lastAheadNs) / span;
    }
    else if (audioNs == lastAudioNs)
        splitLive = splitAhead = 0.0; // (nothing rendered since: no device running)
    lastLiveNs = liveNs, lastAheadNs = aheadNs, lastAudioNs = audioNs;
}

juce::Rectangle<float> PerformanceMeter::barBox() const
{
    auto area = getLocalBounds();
    auto row1 = area.removeFromTop (area.getHeight() / 2).reduced (0, getHeight() < 50 ? 1 : 4); // (round 190qg: as paint)
    row1.removeFromLeft (30);
    row1.removeFromRight (34);
    if (underruns > 0)
        row1.removeFromRight (26);
    return row1.reduced (2, 3).toFloat();
}

juce::Rectangle<float> PerformanceMeter::graphArea() const
{
    if (look == toolbarlayout::Look::live)
        return {};
    // FL: the load bar on top, the running graph below it in the same box; here the box's lower part, under a 5 px bar
    const auto box = barBox();
    return box.getHeight() >= 11.0f ? box.withTrimmedTop (6.0f).reduced (1.0f, 0.0f) : juce::Rectangle<float>();
}

void PerformanceMeter::setFramesPerSecond (int framesPerSecondIn)
{
    fps = juce::jmax (0, framesPerSecondIn); // (painted with the next setValues, which compares what would change)
}

void PerformanceMeter::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        makeMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
}

juce::PopupMenu PerformanceMeter::makeMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("Refresh"));
    const std::pair<int, juce::String> rates[] { { slow, tr ("Slow") }, { medium, tr ("Medium") }, { fast, tr ("Fast") } };
    for (const auto& [id, name] : rates)
        menu.addItem (name, true, refresh == id, [this, id = id] {
            refresh = id;
            if (onRefreshChanged)
                onRefreshChanged();
        });
    // FL's "Misc" section (FL 2026 capture details190kn raw/f08): the voice count / FPS radio pair, then greyed info lines
    menu.addSectionHeader (tr ("Misc"));
    const std::pair<int, juce::String> views[] { { voiceCount, tr ("View voice count") }, { framesPerSecond, tr ("View FPS") } };
    for (const auto& [id, name] : views)
        menu.addItem (name, true, secondView == id, [this, id = id] {
            secondView = id;
            paintedSignature = -1;
            repaint();
            if (onRefreshChanged)
                onRefreshChanged();
        });
    if (const auto [gdi, user] = guiHandles(); gdi >= 0)
        menu.addItem (tr ("Handles: {0} (GDI) / {1} (USER)", { juce::String (gdi), juce::String (user) }), false, false, [] {});
    if (const auto threads = threadCount(); threads > 0)
        menu.addItem (tr ("Threads: {0}", { juce::String (threads) }), false, false, [] {});
    menu.addSeparator();
    menu.addItem (tr ("Plugin performance monitor..."), onOpenMonitor != nullptr, false, [this] {
        if (onOpenMonitor)
            onOpenMonitor();
    });
    return menu;
}

void PerformanceMeter::mouseDoubleClick (const juce::MouseEvent& e)
{
    ++clickSerial; // (round 190zo-C: no breakdown from this double-click's first click)
    if (e.mods.isLeftButtonDown() && onOpenMonitor) // FL: "Double-Click the CPU panel to open the Plugin performance monitor"
        onOpenMonitor();
}

// --- round 190zo-C (ledgers M-memory:3.0:79df70, E-streaming:2.0:3771c3): the RAM readout's breakdown -----------------
namespace
{
juce::String megabytes (std::int64_t bytes)
{
    return juce::String (juce::roundToInt ((double) std::max<std::int64_t> (0, bytes) / (1024.0 * 1024.0))) + " MB";
}

// Name and value on one line, what it means under them; Labels, so the text-fit audit reads them
class MemoryBreakdown final : public juce::Component
{
public:
    MemoryBreakdown (PerformanceMeter& m) : meter (&m)
    {
        setName ("memoryBreakdown");
        title.setText (tr ("Memory"), juce::dontSendNotification);
        title.setFont (theme::font (theme::type::title, true));
        title.setColour (juce::Label::textColourId, theme::colour::textPrimary);
        addAndMakeVisible (title);
        settings.setButtonText (tr ("Cache settings..."));
        settings.setName ("cacheSettings");
        settings.onClick = [this] {
            const auto open = meter != nullptr ? meter->onOpenCacheSettings : nullptr;
            if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
                box->dismiss();
            if (open)
                open();
        };
        addAndMakeVisible (settings);
        refresh();
        startDiskMeasure();
    }

    void refresh()
    {
        if (meter == nullptr)
            return;
        auto parts = meter->currentMemoryParts();
        if (diskBytes >= 0)
            parts.diskCache = diskBytes;
        const auto rows = PerformanceMeter::breakdownRows (parts);
        while (labels.size() < rows.size() * 3)
        {
            auto* l = labels.add (new juce::Label());
            l->setMinimumHorizontalScale (1.0f);
            addAndMakeVisible (l);
        }
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            auto* name = labels[(int) i * 3];
            auto* value = labels[(int) i * 3 + 1];
            auto* note = labels[(int) i * 3 + 2];
            const auto first = i == 0;
            name->setText (rows[i][0], juce::dontSendNotification);
            name->setFont (theme::font (theme::type::body, first));
            name->setColour (juce::Label::textColourId, theme::colour::textPrimary);
            name->setName ("row" + juce::String ((int) i));
            value->setText (rows[i][1], juce::dontSendNotification);
            value->setFont (theme::font (theme::type::body, first));
            value->setJustificationType (juce::Justification::centredRight);
            value->setColour (juce::Label::textColourId, theme::colour::textPrimary);
            value->setName ("value" + juce::String ((int) i));
            note->setText (rows[i][2], juce::dontSendNotification);
            note->setFont (theme::font (theme::type::caption));
            note->setJustificationType (juce::Justification::topLeft);
            note->setColour (juce::Label::textColourId, theme::colour::textSecondary);
            note->setName ("note" + juce::String ((int) i));
            note->setVisible (rows[i][2].isNotEmpty());
        }
        shownRows = (int) rows.size();
        layOut();
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (theme::colour::bg2);
        g.fillRect (getLocalBounds());
        g.setColour (theme::colour::textSecondary.withAlpha (0.25f));
        for (const auto y : separators)
            g.fillRect (12, y, getWidth() - 24, 1);
    }

    void resized() override { layOut(); }

private:
    juce::Component::SafePointer<PerformanceMeter> meter;
    juce::Label title;
    juce::TextButton settings;
    juce::OwnedArray<juce::Label> labels;
    std::vector<int> separators;
    int shownRows = 0;
    std::int64_t diskBytes = -1;

    void layOut()
    {
        constexpr int width = 460, pad = 12, valueWidth = 96;
        const auto lineH = juce::roundToInt (theme::type::body * 1.45f), noteLine = juce::roundToInt (theme::type::caption * 1.35f);
        int y = pad;
        title.setBounds (pad, y, width - 2 * pad, juce::roundToInt (theme::type::title * 1.5f));
        y += title.getHeight() + 4;
        separators.clear();
        for (int i = 0; i < shownRows; ++i)
        {
            auto* name = labels[i * 3];
            auto* value = labels[i * 3 + 1];
            auto* note = labels[i * 3 + 2];
            name->setBounds (pad - 4, y, width - 2 * pad - valueWidth + 4, lineH);
            value->setBounds (width - pad - valueWidth, y, valueWidth + 4, lineH);
            y += lineH;
            if (note->isVisible())
            {
                // the note's lines at this width (two at most)
                juce::GlyphArrangement ga;
                ga.addFittedText (note->getFont(), note->getText(), 0.0f, 0.0f, (float) (width - 2 * pad - 8), 1000.0f, juce::Justification::topLeft, 3, 1.0f);
                const auto lines = juce::jlimit (1, 3, juce::roundToInt (ga.getBoundingBox (0, -1, true).getHeight() / note->getFont().getHeight() + 0.25f));
                note->setBounds (pad - 4, y - 2, width - 2 * pad + 4, lines * noteLine + 2);
                y += lines * noteLine;
            }
            y += 4;
            if (i == 0 || i == shownRows - 3) // (the total apart; the disk and the budget apart)
            {
                separators.push_back (y);
                y += 5;
            }
        }
        settings.setBounds (width - pad - 160, y + 4, 160, 26);
        y += 4 + 26 + pad;
        if (getWidth() != width || getHeight() != y)
            setSize (width, y);
    }

    void startDiskMeasure()
    {
        if (meter == nullptr || meter->diskCacheBytes == nullptr)
            return;
        juce::Thread::launch ([safe = juce::Component::SafePointer<MemoryBreakdown> (this), measure = meter->diskCacheBytes] {
            const auto bytes = measure();
            juce::MessageManager::callAsync ([safe, bytes] {
                if (safe != nullptr)
                {
                    safe->diskBytes = bytes;
                    safe->refresh();
                }
            });
        });
    }
};
} // namespace

std::vector<std::array<juce::String, 3>> PerformanceMeter::breakdownRows (const MemoryParts& p)
{
    std::vector<std::array<juce::String, 3>> rows;
    const auto total = p.self + p.children;
    rows.push_back ({ tr ("Total"), megabytes (total), tr ("LYNX SHARE and the processes it started, as the RAM readout counts them") });
    rows.push_back ({ tr ("Samples in RAM"), megabytes (p.samplesRam + p.stretchedRam),
                      tr ("{0} samples decoded into memory, with their time-stretched copies", { juce::String (p.samples) }) });
    const auto mappedIn = p.mappedResident >= 0 ? p.mappedResident : p.mapped;
    rows.push_back ({ tr ("Samples read from the disk cache"), megabytes (mappedIn),
                      tr ("{0} long samples mapped from the disk ({1}); the system lets these pages go when it needs memory",
                          { juce::String (p.mappedCount), megabytes (p.mapped) }) });
    rows.push_back ({ tr ("Undo history"), megabytes (p.undo), tr ("{0} steps kept (at most 100 steps or 1 GB)", { juce::String (p.undoSteps) }) });
    const auto rest = p.self - p.samplesRam - p.stretchedRam - std::max<std::int64_t> (0, p.mappedResident) - p.undo;
    rows.push_back ({ tr ("Plugins, windows and the rest"), megabytes (rest),
                      tr ("Plugins loaded inside LYNX SHARE, their editors, the engine, fonts and pictures") });
    rows.push_back ({ tr ("Plugin processes"), megabytes (p.children),
                      tr ("{0} processes: plugins in a sandbox or a bridge", { juce::String (p.childCount) }) });
    rows.push_back ({ tr ("Sample copies on disk"), p.diskCache >= 0 ? megabytes (p.diskCache) : tr ("Measuring..."),
                      tr ("The disk cache, not memory: decoded and stretched copies of samples") });
    rows.push_back ({ tr ("Samples in RAM at most"), p.ramBudget > 0 ? megabytes (p.ramBudget) : tr ("No limit"),
                      p.budgetMapped > 0 ? tr ("{0} audio clip samples over it are read from the disk cache", { juce::String (p.budgetMapped) })
                                         : tr ("Over it, audio clip samples are read from the disk cache instead") });
    return rows;
}

PerformanceMeter::MemoryParts PerformanceMeter::currentMemoryParts() const
{
    auto parts = memoryParts != nullptr ? memoryParts() : MemoryParts {};
    if (parts.self <= 0) // (the process figures, unless the caller gave them: shots)
    {
        const auto tree = processTreeMemoryBytes (true); // (round 191p: the breakdown lists the processes afresh)
        parts.self = processMemoryBytes();
        parts.children = std::max<std::int64_t> (0, tree - parts.self);
        parts.childCount = childProcessCount();
    }
    return parts;
}

std::unique_ptr<juce::Component> PerformanceMeter::makeMemoryBreakdown()
{
    return std::make_unique<MemoryBreakdown> (*this);
}

void PerformanceMeter::showMemoryBreakdown()
{
    auto content = makeMemoryBreakdown();
    const auto row2 = getScreenBounds().withTrimmedTop (getHeight() / 2);
    juce::CallOutBox::launchAsynchronously (std::move (content), row2.withWidth (getWidth() * 58 / 100), nullptr);
}

void PerformanceMeter::mouseUp (const juce::MouseEvent& e)
{
    // a click on the RAM readout (the lower row's left part), once it is not the first click of a double-click
    if (look == toolbarlayout::Look::live || ! e.mods.isLeftButtonDown() || e.mouseWasDraggedSinceMouseDown() || e.getNumberOfClicks() != 1
        || e.y < getHeight() / 2 || e.x >= getWidth() * 58 / 100)
        return;
    const auto serial = ++clickSerial;
    juce::Timer::callAfterDelay (juce::MouseEvent::getDoubleClickTimeout() + 20, [safe = juce::Component::SafePointer<PerformanceMeter> (this), serial] {
        if (safe != nullptr && safe->clickSerial == serial && safe->isShowing())
            safe->showMemoryBreakdown();
    });
}

void PerformanceMeter::setRealtime (std::uint64_t over, std::uint64_t late, double peak, const juce::StringArray& units, int device)
{
    const auto count = RtStats::underrunCount (over, late, device);
    if (over > overDeadline || late > lateCalls || count > underruns)
        lastGlitchAt = juce::jmax<juce::uint32> (1, juce::Time::getMillisecondCounter());
    // (round 190kn: repaint only when the panel would look different: a new count, the peak mark's pixel, the red
    // glitch edge coming or going; the hint reads the rest when asked)
    const auto box = barBox();
    auto markX = [&box] (double p) { return p > 0.0 ? juce::roundToInt (box.getWidth() * (float) juce::jlimit (0.0, 1.0, p)) * 2 + (p < 0.85 ? 0 : 1) : -1; };
    const bool glitchLit = lastGlitchAt != 0 && juce::Time::getMillisecondCounter() - lastGlitchAt < 5000;
    const bool changed = count != underruns || markX (peak) != markX (peakLoad) || glitchLit != glitchShown;
    overDeadline = over;
    lateCalls = late;
    deviceUnderruns = device;
    underruns = count;
    peakLoad = peak;
    heaviest = units;
    glitchShown = glitchLit;
    if (changed)
        repaint();
}

void PerformanceMeter::setLook (toolbarlayout::Look l)
{
    if (l != look)
    {
        look = l;
        repaint();
    }
}

void PerformanceMeter::paint (juce::Graphics& g)
{
    using namespace theme;
    if (look == toolbarlayout::Look::live) // round 190iv: Live's CPU box (CL-2: "26 %" over its orange load bar)
    {
        const auto area = getLocalBounds();
        paintLiveBox (g, area, false);
        const auto load = (float) juce::jlimit (0.0, 1.0, cpuSmoothed);
        if (load > 0.0f)
        {
            g.setColour (live::lit);
            g.fillRect (area.withWidth (juce::jmax (1, juce::roundToInt ((float) area.getWidth() * load))));
        }
        if (lastGlitchAt != 0 && juce::Time::getMillisecondCounter() - lastGlitchAt < 5000)
        {
            g.setColour (colour::meterClip);
            g.drawRect (area, 1);
        }
        paintLiveText (g, juce::String (juce::roundToInt (cpuSmoothed * 100.0)) + " %", area);
        return;
    }
    auto area = getLocalBounds();
    const auto pad = getHeight() < 50 ? 1 : 4; // (round 190qg: FL's one-row toolbar gives the panel ~37 px)
    auto row1 = area.removeFromTop (area.getHeight() / 2).reduced (0, pad);
    auto row2 = area.reduced (0, pad);
    const juce::Font caption (font (type::caption - 1.0f, true)), number (font (type::caption));

    // CPU: caption, bar, percent
    g.setFont (caption);
    g.setColour (colour::textSecondary); // (round 190oj: the caption was 3.98:1)
    g.drawText (tr ("CPU"), row1.removeFromLeft (30), juce::Justification::centredLeft, false);
    g.setFont (number);
    g.setColour (colour::textSecondary);
    g.drawText (juce::String (juce::roundToInt (cpuSmoothed * 100.0)) + "%", row1.removeFromRight (34), juce::Justification::centredRight, false);
    if (underruns > 0) // FL's underrun counter, next to the percentage
    {
        g.setColour (colour::meterClip);
        g.drawText (underruns > 999 ? juce::String ("999+") : juce::String ((juce::int64) underruns), row1.removeFromRight (26),
                    juce::Justification::centredRight, false);
    }
    const auto box = row1.reduced (2, 3).toFloat();
    g.setColour (colour::bg0);
    g.fillRoundedRectangle (box, 2.0f);
    // round 190kn: FL's running CPU graph in the box's lower part (the load bar shrinks to the top 5 px)
    const auto graph = graphArea();
    const auto bar = graph.isEmpty() ? box : box.withHeight (5.0f);
    if (! graph.isEmpty() && cpuHistoryCount > 1)
    {
        const auto n = juce::jmin (cpuHistoryCount, juce::jmax (2, (int) graph.getWidth()));
        const auto step = graph.getWidth() / (float) (n - 1);
        g.setColour (colour::textSecondary.withAlpha (0.8f));
        auto yOf = [&] (float v) { return std::round (graph.getBottom() - 1.0f - v * (graph.getHeight() - 1.0f)); };
        // newest on the right: 1 px columns joined, so a spike shows as FL's thin vertical line
        float lastY = yOf (cpuHistory[(std::size_t) (historySize - n)]);
        for (int i = 1; i < n; ++i)
        {
            const auto y = yOf (cpuHistory[(std::size_t) (historySize - n + i)]);
            const auto x0 = std::round (graph.getRight() - (float) (n - i) * step), x1 = std::round (graph.getRight() - (float) (n - 1 - i) * step);
            g.fillRect (juce::Rectangle<float> (x0, juce::jmin (lastY, y), 1.0f, std::abs (y - lastY) + 1.0f));
            g.fillRect (juce::Rectangle<float> (x0, y, juce::jmax (1.0f, x1 - x0), 1.0f));
            lastY = y;
        }
    }
    const auto load = (float) juce::jlimit (0.0, 1.0, cpuSmoothed);
    g.setColour (load < 0.6f ? colour::meterLow : load < 0.85f ? colour::meterMid : colour::meterClip);
    if (load > 0.0f)
        g.fillRoundedRectangle (bar.withWidth (juce::jmax (2.0f, bar.getWidth() * load)), 2.0f);
    // the highest callback load since the last update (a thin mark), and a red edge for a few seconds after a
    // callback missed its deadline (an audible crackle)
    if (peakLoad > 0.0)
    {
        const auto x = bar.getX() + bar.getWidth() * (float) juce::jlimit (0.0, 1.0, peakLoad);
        g.setColour (peakLoad < 0.85 ? colour::textSecondary : colour::meterClip);
        g.fillRect (juce::Rectangle<float> (x - 1.0f, bar.getY(), 2.0f, bar.getHeight()));
    }
    if (lastGlitchAt != 0 && juce::Time::getMillisecondCounter() - lastGlitchAt < 5000)
    {
        g.setColour (colour::meterClip);
        g.drawRoundedRectangle (bar.expanded (1.0f), 2.0f, 1.0f);
    }

    // memory and polyphony
    auto left = row2.removeFromLeft (row2.getWidth() * 58 / 100);
    g.setFont (caption);
    g.setColour (colour::textSecondary); // (round 190oj: the caption was 3.98:1)
    g.drawText (tr ("RAM"), left.removeFromLeft (30), juce::Justification::centredLeft, false);
    g.setFont (number);
    g.setColour (colour::textSecondary);
    g.drawText (memory > 0 ? juce::String (juce::roundToInt ((double) memory / (1024.0 * 1024.0))) + " MB" : juce::String ("-"), left,
                juce::Justification::centredLeft, false);
    g.setFont (caption);
    g.setColour (colour::textDisabled);
    if (secondView == framesPerSecond) // round 190ld: FL's "View FPS" (FL 2026: "143" and a 14 x 11 grey "FPS" badge after it)
    {
        const auto badge = row2.removeFromRight (16).withSizeKeepingCentre (16, 11).toFloat();
        g.setColour (juce::Colour (0xff596267));
        g.fillRoundedRectangle (badge, 1.5f);
        g.setColour (colour::bg0);
        g.setFont (font (type::caption - 3.0f, true));
        g.drawText ("FPS", badge, juce::Justification::centred, false);
        row2.removeFromRight (3);
        g.setFont (number);
        g.setColour (fps > 0 ? colour::textPrimary : colour::textSecondary);
        g.drawText (juce::String (fps), row2, juce::Justification::centredRight, false);
        return;
    }
    g.drawText (tr ("POLY"), row2.removeFromLeft (32), juce::Justification::centredLeft, false);
    g.setFont (number);
    g.setColour (voices > 0 ? colour::textPrimary : colour::textSecondary);
    g.drawText (juce::String (voices), row2, juce::Justification::centredRight, false);
}

// --- MIDI activity light ---------------------------------------------------------------------------

void MidiActivityLight::update (std::uint32_t count, const juce::StringArray& activeInputs, std::uint32_t projectLinked, std::uint32_t globalLinked)
{
    const auto wasLit = litFrames > 0;
    const auto shownKind = paintedKind;
    if (seenCount && (count != lastCount || projectLinked != lastProject || globalLinked != lastGlobal))
    {
        litFrames = 6; // ~0.2 s after the last message
        // (a link takes its message on the message thread a frame after the count: the link's colour wins)
        kind = projectLinked != lastProject ? Kind::project : globalLinked != lastGlobal ? Kind::global
             : (kind == Kind::project || kind == Kind::global) && wasLit ? kind : Kind::unhandled;
    }
    else if (litFrames > 0)
        --litFrames;
    seenCount = true;
    lastCount = count;
    lastProject = projectLinked;
    lastGlobal = globalLinked;
    paintedKind = kind;

    if (activeInputs != inputs)
    {
        inputs = activeInputs;
        setTooltip (hintAt ({}).text);
    }

    if (wasLit != (litFrames > 0) || (litFrames > 0 && shownKind != kind))
        repaint();
}

void MidiActivityLight::beat (bool barStart)
{
    if (litFrames > 0 && (kind == Kind::project || kind == Kind::global || kind == Kind::unhandled) && litFrames > 3)
        return; // (incoming MIDI just lit it: that stays readable)
    kind = paintedKind = barStart ? Kind::bar : Kind::beat;
    litFrames = 3; // a short blink (~0.1 s)
    repaint();
}

void ChordPanel::setText (const juce::String& newText)
{
    if (newText != text)
    {
        text = newText;
        repaint();
    }
}

void ChordPanel::paint (juce::Graphics& g)
{
    using namespace theme;
    const auto area = getLocalBounds();
    g.setColour (colour::bg1);
    g.fillRoundedRectangle (area.toFloat(), radius::md);
    g.setColour (colour::textPrimary);
    // past eight characters the name gets smaller, down to what fits (FL: its size minus 1.15 per character)
    const auto base = juce::jmin (20.0f, (float) area.getHeight() * 0.55f);
    auto readoutFont = monoFont (juce::jmax (9.0f, base - 1.15f * (float) juce::jmax (0, text.length() - 8)));
    for (int i = 0; i < 10 && textcache::stringWidth (readoutFont, text) > (float) area.getWidth() - 6.0f; ++i)
        readoutFont = readoutFont.withHeight (readoutFont.getHeight() * 0.92f);
    g.setFont (readoutFont);
    g.drawText (text, area, juce::Justification::centred, false);
}

void ChordPanel::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() && onMenu)
        onMenu();
}

ui::Hint ChordPanel::hintAt (juce::Point<int>)
{
    // issue #303 (round 190ri): while nothing is detected ("---") the hint says what the panel is for
    if (text.trim().isEmpty() || text.removeCharacters ("- ").isEmpty())
        return { tr ("Chord detection: play notes (MIDI keyboard or the typing keyboard) or select notes in the Piano roll and the chord's name shows here  [RMB] chord style and display delay"),
                 {}, false, true };
    return { tr ("Detected chord"), {}, false, true };
}

// --- Ableton Link toggle (round 190gl) ---------------------------------------------------------------------------

juce::String LinkToggle::text() const
{
    if (! on)
        return trc ("@Ableton Link: Link");
    return (peers == 1 ? trc ("@Ableton Link: {0} Link") : trc ("@Ableton Link: {0} Links")).replace ("{0}", juce::String (peers));
}

int LinkToggle::idealWidth (int)
{
    // (rollup 0.1.28, coordinator: a small switch like the reference's control-bar toggle and the toolbar's own
    // switches — the small type, a short box, a narrow arrow)
    const auto f = theme::font (theme::type::small, true);
    auto widest = 0.0f;
    for (const auto* t : { "@Ableton Link: Link", "@Ableton Link: {0} Links" })
        widest = juce::jmax (widest, textcache::stringWidth (f, trc (t).replace ("{0}", "88")));
    return juce::roundToInt (widest) + 12 + arrowWidth + 2;
}

void LinkToggle::update()
{
    const auto& link = engine.getLink();
    const auto nowOn = link.isEnabled();
    const auto nowPeers = nowOn ? link.peers() : 0;
    if (nowOn != on || nowPeers != peers)
    {
        on = nowOn;
        peers = nowPeers;
        repaint();
    }
}

void LinkToggle::setLook (toolbarlayout::Look l)
{
    if (l != look)
    {
        look = l;
        repaint();
    }
}

void LinkToggle::paint (juce::Graphics& g)
{
    using namespace theme;
    if (look == toolbarlayout::Look::live) // round 190iv: Live's toggle box, lit orange while on
    {
        const auto arrowBox = arrowArea();
        const auto main = boxArea().withTrimmedRight (arrowBox.getWidth() + 2);
        const auto over = isMouseOver (true);
        paintLiveBox (g, main, over, on);
        paintLiveText (g, text(), main, on);
        paintLiveBox (g, arrowBox, over);
        paintLiveArrow (g, arrowBox, live::text);
        return;
    }
    const auto arrow = arrowArea();
    const auto main = boxArea().withTrimmedRight (arrow.getWidth() + 2);
    const auto over = isMouseOver (true);
    // the switch, small like the reference's control-bar toggle and lit like the toolbar's other switches (metronome,
    // count-in: the raised surface with the theme's accent on it; rollup 0.1.28, coordinator)
    g.setColour (on ? colour::bg6 : (over ? colour::bg5 : colour::bg4));
    g.fillRoundedRectangle (main.toFloat(), radius::sm);
    if (on)
    {
        g.setColour (colour::accent.withAlpha (theme::alpha::line));
        g.drawRoundedRectangle (main.toFloat().reduced (0.5f), radius::sm, 1.0f);
    }
    g.setColour (on ? colour::accent : (over ? colour::textPrimary : colour::textSecondary));
    auto f = font (type::small, true);
    const auto label = text();
    for (int i = 0; i < 8 && textcache::stringWidth (f, label) > (float) main.getWidth() - 6.0f; ++i)
        f = f.withHeight (f.getHeight() * 0.92f);
    g.setFont (f);
    g.drawText (label, main, juce::Justification::centred, false);
    // the drop-down arrow beside it
    if (over)
    {
        g.setColour (colour::bg5);
        g.fillRoundedRectangle (arrow.toFloat(), radius::sm);
    }
    const auto a = arrow.toFloat().withSizeKeepingCentre (7.0f, 4.0f);
    juce::Path tri;
    tri.addTriangle (a.getX(), a.getY(), a.getRight(), a.getY(), a.getCentreX(), a.getBottom());
    g.setColour (colour::textSecondary);
    g.fillPath (tri);
}

void LinkToggle::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || arrowArea().contains (e.getPosition()))
    {
        showMenu();
        return;
    }
    if (e.mods.isLeftButtonDown())
    {
        engine.setLinkEnabled (! engine.getLink().isEnabled());
        update();
    }
}

void LinkToggle::showMenu()
{
    makeMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
}

juce::PopupMenu LinkToggle::makeMenu()
{
    // the reference DAW's drop-down: Link on / off and "Configure Link..." (its Link Audio items: LYNX has no Link Audio)
    juce::PopupMenu menu;
    const auto linkOn = engine.getLink().isEnabled();
    menu.addItem (trc ("@Ableton Link: Link"), true, linkOn, [this, linkOn] {
        engine.setLinkEnabled (! linkOn);
        update();
    });
    menu.addSeparator();
    menu.addItem (tr ("Configure Link..."), [this] {
        if (onConfigure)
            onConfigure();
    });
    return menu;
}

ui::Hint LinkToggle::hintAt (juce::Point<int> position)
{
    ui::Hint h;
    if (arrowArea().contains (position))
        h.text = tr ("Ableton Link options");
    else
        h.text = on ? tr ("Ableton Link is on: the tempo and the beat are shared with the other apps and devices in the session. Click to leave it")
                    : tr ("Ableton Link: share the tempo and the beat with other apps and devices on the network. Click to join");
    return h;
}

void KeyPanel::setText (const juce::String& keyName)
{
    if (keyName != text)
    {
        text = keyName;
        repaint();
    }
}

void KeyPanel::setLook (toolbarlayout::Look l)
{
    if (l != look)
    {
        look = l;
        repaint();
    }
}

void KeyPanel::setScaleParts (bool on, const juce::String& root, const juce::String& mode)
{
    if (on != scaleOn || root != rootText || mode != modeText)
    {
        scaleOn = on;
        rootText = root;
        modeText = mode;
        if (threeParts())
            repaint();
    }
}

bool KeyPanel::threeParts() const noexcept { return look == toolbarlayout::Look::live && livescale::shown; }

void KeyPanel::mouseMove (const juce::MouseEvent& e)
{
    const auto part = threeParts() ? (int) livescale::partAt (e.x, getWidth()) : -1;
    if (part != hoveredPart)
    {
        hoveredPart = part;
        repaint();
    }
}

// Round 190oo (O-5): Live 12's scale switch, root and mode (live-arrangement-audiolane.png at 100 %: #363636 boxes, the
// switch's glyph #b5b5b5; the choosers' text and arrows dimmed while the switch is off — Live's #696969 reads 2.4:1 on
// #363636, so LYNX dims to #9e9e9e, 4.5:1). The switch on: Live's lit #ffad56 with the dark glyph.
void KeyPanel::paintThreeParts (juce::Graphics& g)
{
    const auto parts = livescale::split (getWidth());
    const auto h = getHeight();
    const auto over = isMouseOver (true);
    const juce::Rectangle<int> toggle (parts.toggleX, 0, parts.toggleW, h), root (parts.rootX, 0, parts.rootW, h), mode (parts.modeX, 0, parts.modeW, h);
    paintLiveBox (g, toggle, over && hoveredPart == 0, scaleOn);
    paintLiveBox (g, root, over && hoveredPart == 1);
    paintLiveBox (g, mode, over && hoveredPart == 2);

    // "♭#": a flat at the lower left, a sharp raised at the upper right (LYNX vectors)
    {
        const auto ink = scaleOn ? live::onLit : live::text;
        const auto side = juce::jmin ((float) toggle.getWidth() - 4.0f, (float) h - 4.0f, 13.0f);
        const auto b = toggle.toFloat().withSizeKeepingCentre (side, side);
        juce::Path flat;
        const auto fx = b.getX() + side * 0.12f, fTop = b.getY() + side * 0.22f, fBottom = b.getBottom() - side * 0.04f;
        flat.startNewSubPath (fx, fTop);
        flat.lineTo (fx, fBottom);
        flat.quadraticTo (fx + side * 0.38f, fBottom - side * 0.14f, fx + side * 0.30f, fBottom - side * 0.32f);
        flat.quadraticTo (fx + side * 0.18f, fBottom - side * 0.42f, fx, fBottom - side * 0.24f);
        juce::Path sharp;
        const auto sx = b.getX() + side * 0.48f, sw = side * 0.48f, sy = b.getY(), sh = side * 0.56f;
        sharp.startNewSubPath (sx + sw * 0.30f, sy + sh * 0.02f);
        sharp.lineTo (sx + sw * 0.22f, sy + sh);
        sharp.startNewSubPath (sx + sw * 0.78f, sy);
        sharp.lineTo (sx + sw * 0.70f, sy + sh * 0.98f);
        sharp.startNewSubPath (sx, sy + sh * 0.40f);
        sharp.lineTo (sx + sw, sy + sh * 0.30f);
        sharp.startNewSubPath (sx, sy + sh * 0.74f);
        sharp.lineTo (sx + sw, sy + sh * 0.64f);
        g.setColour (ink);
        g.strokePath (flat, juce::PathStrokeType (1.2f));
        g.strokePath (sharp, juce::PathStrokeType (1.0f));
    }

    const auto dim = juce::Colour (0xff9e9e9e);
    const auto ink = scaleOn ? live::text : dim;
    g.setFont (theme::font (theme::type::caption));
    g.setColour (ink);
    g.drawFittedText (rootText, root.withTrimmedRight (10).reduced (3, 0), juce::Justification::centredLeft, 1, 1.0f);
    paintLiveArrow (g, root, ink);
    g.setColour (ink);
    g.drawFittedText (modeText, mode.withTrimmedRight (10).reduced (3, 0), juce::Justification::centredLeft, 1, 1.0f);
    paintLiveArrow (g, mode, ink);
}

void KeyPanel::paint (juce::Graphics& g)
{
    using namespace theme;
    if (threeParts()) // round 190oo (O-5, LYNX extra): Live's scale switch + root + mode
    {
        paintThreeParts (g);
        return;
    }
    if (look == toolbarlayout::Look::live) // round 190iv: Live's key / scale box ("C# minor ▾")
    {
        const auto area = getLocalBounds();
        paintLiveBox (g, area, isMouseOver (true));
        paintLiveText (g, text.isEmpty() ? tr ("No scale") : text, area.withTrimmedRight (10), false, juce::Justification::centredLeft);
        paintLiveArrow (g, area, live::text);
        return;
    }
    if (look == toolbarlayout::Look::simple) // round 190iv: BandLab's Key capsule ("D min"; "Key" while there is none)
    {
        const auto area = getLocalBounds().toFloat();
        g.setColour (isMouseOver (true) ? colour::bg5 : colour::bg4);
        g.fillRoundedRectangle (area, area.getHeight() / 2.0f);
        const auto none = text.isEmpty();
        auto f = font (px (15.0f), ! none);
        const auto shown = none ? tr ("Key") : text;
        for (int i = 0; i < 8 && textcache::stringWidth (f, shown) > area.getWidth() - 20.0f; ++i)
            f = f.withHeight (f.getHeight() * 0.92f);
        g.setFont (f);
        g.setColour (none ? colour::textSecondary : colour::textPrimary);
        g.drawText (shown, area, juce::Justification::centred, false);
        return;
    }
    auto area = getLocalBounds();
    g.setColour (isMouseOver (true) ? colour::bg2 : colour::bg1);
    g.fillRoundedRectangle (area.toFloat(), radius::md);
    area.reduce (7, 3);
    // the menu arrow on the right
    const auto arrow = area.removeFromRight (9).toFloat();
    juce::Path tri;
    tri.addTriangle (arrow.getX(), arrow.getCentreY() - 2.0f, arrow.getRight(), arrow.getCentreY() - 2.0f, arrow.getCentreX(), arrow.getCentreY() + 3.0f);
    g.setColour (colour::textSecondary);
    g.fillPath (tri);
    area.removeFromRight (3);
    // "Key" over the name (no key: "none", dimmed)
    const auto caption = area.removeFromTop (juce::jmax (12, area.getHeight() * 2 / 5));
    g.setFont (font (type::caption));
    g.drawText (tr ("Key"), caption, juce::Justification::bottomLeft, false);
    const auto none = text.isEmpty();
    g.setColour (none ? colour::textSecondary : colour::textPrimary);
    auto nameFont = font (type::body, ! none).withHeight (juce::jmin (17.0f, (float) area.getHeight() * 0.8f));
    const auto shown = none ? tr ("none") : text;
    for (int i = 0; i < 8 && textcache::stringWidth (nameFont, shown) > (float) area.getWidth(); ++i)
        nameFont = nameFont.withHeight (nameFont.getHeight() * 0.92f);
    g.setFont (nameFont);
    g.drawText (shown, area, juce::Justification::centredLeft, true);
}

void KeyPanel::mouseDown (const juce::MouseEvent& e)
{
    if (threeParts() && e.mods.isLeftButtonDown() && ! e.mods.isPopupMenu() && onPart) // round 190oo (O-5)
    {
        onPart ((int) livescale::partAt (e.x, getWidth()));
        return;
    }
    if ((e.mods.isLeftButtonDown() || e.mods.isPopupMenu()) && onClick)
        onClick();
}

ui::Hint KeyPanel::hintAt (juce::Point<int> position)
{
    if (threeParts()) // round 190oo (O-5)
        switch (livescale::partAt (position.x, getWidth()))
        {
            case livescale::Part::toggle:
                return { tr ("Scale: on, the project key is used; off, no key. Right-click for the Key menu"), scaleOn ? tr ("On") : tr ("Off"), false, true };
            case livescale::Part::root:
                return { tr ("Root"), rootText, false, true };
            case livescale::Part::mode:
                return { tr ("Scale"), modeText, false, true };
        }
    return { tr ("Project key: the scale the song is in. Click to choose it, or to guess it from the notes"), {}, false, false };
}

void ChordHint::setText (const juce::String& newText)
{
    if (newText != text)
    {
        text = newText;
        repaint();
    }
}

void ChordHint::paint (juce::Graphics& g)
{
    juce::GlyphArrangement glyphs;
    glyphs.addFittedText (theme::font (theme::type::body, true).withHeight (17.0f), text, 2.0f, 0.0f, (float) getWidth() - 4.0f, (float) getHeight(),
                          juce::Justification::centredLeft, 1, 1.0f);
    juce::Path outline;
    glyphs.createPath (outline);
    g.setColour (juce::Colours::black);
    g.strokePath (outline, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colours::white);
    g.fillPath (outline);
}

void MidiActivityLight::paint (juce::Graphics& g)
{
    const auto size = juce::jmin ((float) getWidth(), (float) getHeight()) * 0.36f;
    const auto led = getLocalBounds().toFloat().withSizeKeepingCentre (size, size);
    const auto lit = litFrames > 0;
    // FL's colours (round 190ld): orange = a project link took it, blue = a global link (and the bar's first beat of
    // the MIDI Sync light), green = no link used it (and the other beats)
    const auto litColour = kind == Kind::project ? theme::colour::warning
                         : kind == Kind::global || kind == Kind::bar ? theme::colour::info : theme::colour::ledOn;

    if (lit) // a soft glow around the lit light
    {
        g.setColour (litColour.withAlpha (0.25f));
        g.fillEllipse (led.expanded (size * 0.35f));
    }
    g.setColour (lit ? litColour : (inputs.isEmpty() ? theme::colour::bg4 : theme::colour::ledOff));
    g.fillEllipse (led);
    g.setColour (theme::colour::borderStrong);
    g.drawEllipse (led, 1.0f);
}

void MidiActivityLight::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasClicked() && onReconnect != nullptr)
        onReconnect();
}

ui::Hint MidiActivityLight::hintAt (juce::Point<int>)
{
    ui::Hint h;
    h.text = tr ("MIDI input: blinks when a connected device sends MIDI: orange = a project link used it, blue = a global link, green = nothing linked. With master sync sent it blinks on each beat, blue on each bar. Click to reconnect the MIDI inputs.");
    h.text << "  " << (inputs.isEmpty() ? tr ("No MIDI input is open.") : tr ("Open: {0}", { inputs.joinIntoString (", ") }));
    return h;
}

ui::Hint PerformanceMeter::hintAt (juce::Point<int> p)
{
    ui::Hint h;

    if (p.y < getHeight() / 2)
    {
        // (round 190ok, D1: the smart-disable tip first while it holds, so the hint bar's two lines show it)
        h.text = smartTipText.isNotEmpty() ? smartTipText + "  " : juce::String();
        h.text << tr ("CPU: how much of the audio deadline the processing takes; near 100% the sound breaks up");
        if (bufferSamples > 0 && bufferRate > 0.0) // (round 190xv, pro audit DET:47: the deadline itself)
            h.text << "  " << tr ("Audio buffer: {0} samples = {1} ms at {2} Hz",
                                  { juce::String (bufferSamples), juce::String (1000.0 * bufferSamples / bufferRate, 1), juce::String (juce::roundToInt (bufferRate)) });
        if (underruns > 0)
            h.text << "  " << tr ("{0} underruns (the sound broke up; red number)", { juce::String ((juce::int64) underruns) });
        if (overDeadline > 0 || lateCalls > 0)
            h.text << "  " << tr ("{0} audio blocks missed the deadline (crackles), the device called late {1} times; log: audio-glitches.log",
                                  { juce::String ((juce::int64) overDeadline), juce::String ((juce::int64) lateCalls) });
        if (! heaviest.isEmpty())
            h.text << "  " << tr ("Heaviest: {0}", { heaviest.joinIntoString (", ") });
        if (dropoutText.isNotEmpty())
            h.text << "  " << dropoutText;
        if (underruns > 0 && driverTip.isNotEmpty())
            h.text << "  " << tr ("Tip: Windows Audio (shared) drops out more easily; choose the ASIO driver \"{0}\" in Options > Audio settings.",
                                  { driverTip });
        h.value = juce::String (cpu * 100.0, 1) + "%" + (peakLoad > 0.0 ? "  (" + tr ("peak {0}%", { juce::String (juce::roundToInt (peakLoad * 100.0)) }) + ")" : juce::String());
        // round 190of (P24): with render-ahead at work, its two parts (the bar shows the live part: the deadline)
        if (splitAhead >= 0.0005)
            h.text << "  " << tr ("Live part {0}%, rendered ahead {1}% (together {2}% of one core).",
                                  { juce::String (splitLive * 100.0, 1), juce::String (splitAhead * 100.0, 1), juce::String ((splitLive + splitAhead) * 100.0, 1) });
        if (look != toolbarlayout::Look::live)
            h.text << "  " << tr ("The graph under the bar is the load over the last seconds.");
        h.text << "  " << tr ("[Double-click] plugin performance monitor  [RMB] refresh rate");
        h.hasMenu = true;
    }
    else if (p.x < getWidth() * 58 / 100)
    {
        h.text = tr ("RAM: memory used by LYNX SHARE (samples, plugins, undo history)");
        if (look != toolbarlayout::Look::live) // (round 190zo-C)
            h.text << "  " << tr ("[LMB] what the memory is made of");
        h.value = juce::String ((double) memory / (1024.0 * 1024.0), 0) + " MB";
    }
    else
    {
        h.text = tr ("Polyphony: voices being mixed now (notes sounding and still releasing, audio and automation clips playing)");
        h.value = juce::String (voices) + "  (" + tr ("max {0}", { juce::String (peakVoices) }) + ")";
    }

    return h;
}

// --- output monitor ------------------------------------------------------------------------------

bool OutputMonitor::update (double nowMs)
{
    if (! isShowing() || getWidth() <= 0)
    {
        stopOverlay();
        return false;
    }

    // the time since the last frame (the falloffs below are per 1/30 s, as when this ran on a 30 Hz timer)
    const auto elapsed = lastMs > 0.0 ? juce::jlimit (0.0, 250.0, nowMs - lastMs) : 1000.0 / 30.0;
    lastMs = nowMs;
    constexpr auto columnPeriod = 1000.0 / 30.0;

    engine.copyScope (samples.data(), (int) samples.size());
    if (stereoScope) // (round 190mv: FL's Stereo, the sides from mid and side)
        engine.copyScopeSide (sideSamples.data(), (int) sideSamples.size());
    // issue #419 (round 190vm, yannikthegenius): what the scope shows of silence is the flat line, frame after frame. A
    // value that is not a number (a plugin's NaN / infinity) drew a line from top to bottom whenever the toolbar repainted
    // the stopped display, and a level under what can show (a noise floor, denormals) moved the line by fractions of a
    // pixel from one repaint to the next: the display flickered between a dash and a cross while nothing played
    float now = steadyScope (samples, sideSamples);

    peak = juce::jmax (now, peak * ui::fallFor (0.82f, elapsed)); // fast attack, smooth fall

    holdMs -= elapsed;
    if (now >= held || holdMs <= 0.0)
    {
        held = now;
        holdMs = 1000.0; // the hold line stays about a second
    }

    if (now >= 0.999f)
        clipMs = 2000.0;
    else
        clipMs = juce::jmax (0.0, clipMs - elapsed);

    // round 190kn: the stereo bars (FL's output panel), the same laws per side as the mono meter above
    float sideNow[2] {};
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto v = engine.takeOutputPeak (ch);
        sideNow[ch] = v;
        const auto c = (std::size_t) ch;
        sidePeak[c] = juce::jmax (v, sidePeak[c] * ui::fallFor (0.82f, elapsed));
        sideHoldMs[c] -= elapsed;
        if (v >= sideHeld[c] || sideHoldMs[c] <= 0.0)
        {
            sideHeld[c] = v;
            sideHoldMs[c] = 1000.0;
        }
        sideClipMs[c] = v >= 0.999f ? 2000.0 : juce::jmax (0.0, sideClipMs[c] - elapsed);
        if (toolbarextras::meterValues) // (round 190so: the numbers beside the bars, the highest since a reset)
            sideMax[c] = juce::jmax (sideMax[c], v);
    }
    now = juce::jmax (now, juce::jmax (sideNow[0], sideNow[1]));

    // silence after everything has fallen to zero (meter, hold, clip, the long view's history, the spectrum bands)
    // looks the same frame after frame: stop repainting while nothing plays (REA round 116, idle CPU). Below -80 dB
    // (a plugin's noise floor, a reverb's last tail) nothing shows: a 0.003 px wiggle on the scope, under the
    // spectrum's -72 dB floor (round 174e: it kept the toolbar repainting at the display's rate while stopped)
    constexpr auto visible = 1.0e-4f;
    silentMs = now > visible ? 0.0 : juce::jmin (silentMs + elapsed, 1.0e9);
    if (silentMs > ((double) history.size() + 90.0) * columnPeriod)
    {
        peak = held = column = 0.0f;
        sidePeak.fill (0.0f);
        sideHeld.fill (0.0f);
        bands.fill (0.0f);
        columnMs = 0.0;
        stopOverlay();
        return false;
    }
    // Round 190sb (the first 15 s after start-up): the oscilloscope and the spectrum stop once the silence has let every
    // part of their picture fall out of sight (the bars below -60 dB, no hold line, no clip light, the bands under
    // 1e-4 of their height), not only when the long view's 8.5 s of history has scrolled out too: the start-up sound
    // kept the toolbar at the display's rate for ~13 s after every start (1-20 % of a core on the message thread,
    // Windows), the same picture over and over. The long view's history still scrolls at the idle poll's rate, so
    // switching to it shows what it would have.
    const auto settled = mode != longView && silentMs > 0.0 && clipMs <= 0.0 && sideClipMs[0] <= 0.0 && sideClipMs[1] <= 0.0
                         && sideHeld[0] == 0.0f && sideHeld[1] == 0.0f && sidePeak[0] < 1.0e-3f && sidePeak[1] < 1.0e-3f
                         && std::all_of (bands.begin(), bands.end(), [] (float b) { return b < visible; });
    if (settled)
    {
        peak = held = 0.0f; // (none of these show: the bars start at -60 dB, the bands' height is under 1e-4)
        sidePeak.fill (0.0f);
        bands.fill (0.0f);
        stopOverlay();
    }

    // long view: the level scrolls from right to left, one column per 1/30 s (the loudest frame of it)
    column = juce::jmax (column, now);
    columnMs += elapsed;
    if (columnMs >= columnPeriod)
    {
        const auto columns = juce::jmin ((int) history.size(), (int) (columnMs / columnPeriod));
        columnMs -= columns * columnPeriod;
        std::rotate (history.begin(), history.begin() + columns, history.end());
        std::fill (history.end() - columns, history.end(), column);
        column = 0.0f;
        if (mode == longView)
            frameChanged();
    }
    if (settled)
        return false; // (the idle poll goes on stepping it: the display's rate again at the next sound)

    if (mode == spectrum)
    {
        // Hann-windowed FFT of the last 1024 samples, folded into log-spaced bands (20 Hz..20 kHz)
        static juce::dsp::FFT fft (10);
        std::array<float, 2048> data {};
        for (std::size_t i = 0; i < samples.size(); ++i)
            data[i] = samples[i] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (samples.size() - 1)));
        fft.performFrequencyOnlyForwardTransform (data.data(), true);

        const auto rate = juce::jmax (8000.0, engine.getTransport().sampleRate.load());
        const auto fall = ui::fallFor (0.85f, elapsed);
        for (std::size_t b = 0; b < bands.size(); ++b)
        {
            const auto f0 = 20.0 * std::pow (1000.0, (double) b / (double) bands.size());
            const auto f1 = 20.0 * std::pow (1000.0, (double) (b + 1) / (double) bands.size());
            auto i0 = (int) (f0 / rate * 1024.0), i1 = juce::jmax (i0 + 1, (int) (f1 / rate * 1024.0));
            i0 = juce::jlimit (1, 511, i0);
            i1 = juce::jlimit (i0 + 1, 512, i1);
            float m = 0.0f;
            for (auto i = i0; i < i1; ++i)
                m = juce::jmax (m, data[(std::size_t) i]);
            const auto db = juce::Decibels::gainToDecibels (m / 256.0f, -72.0f);
            const auto level = juce::jlimit (0.0f, 1.0f, (db + 72.0f) / 72.0f);
            bands[b] = juce::jmax (level, bands[b] * fall); // fast up, smooth fall
        }
    }

    // (the long view only moves with its columns, above; the scope and the spectrum every frame)
    if (mode != longView)
        frameChanged();
    else if (gpuDisplay.isShowing())
        frameChanged(); // (the stereo bars move every frame: on the overlay that is the whole picture)
    else
        repaint (barsArea().getSmallestIntegerContainer()); // (the stereo bars move every frame)
    return true;
}

float OutputMonitor::steadyScope (std::array<float, 1024>& samples, std::array<float, 1024>& side) noexcept
{
    float now = 0.0f;
    for (auto& s : samples)
    {
        if (! std::isfinite (s))
            s = 0.0f;
        now = juce::jmax (now, std::abs (s));
    }
    for (auto& s : side)
        if (! std::isfinite (s))
            s = 0.0f;
    if (now <= scopeVisible) // (#419: under -80 dB the scope draws the flat line, not the noise)
    {
        std::fill (samples.begin(), samples.end(), 0.0f);
        std::fill (side.begin(), side.end(), 0.0f);
    }
    return now;
}

std::atomic<int>& OutputMonitor::overlayFrames()
{
    static std::atomic<int> n { 0 };
    return n;
}

void OutputMonitor::frameChanged()
{
    static const bool wanted = [] {
#if JUCE_WINDOWS
        const auto* v = std::getenv ("LYNX_SCOPE_OVERLAY");
        return v == nullptr || juce::String (v) != "0";
#else
        return false; // (the X11 / macOS overlays send a whole picture per frame: no gain over the repaint there)
#endif
    }();
    if (wanted)
    {
        const auto was = gpuDisplay.isShowing();
        const auto area = getLocalBounds();
        if (gpuDisplay.show ({ 0.0f, area, area, ++overlayKey }))
        {
            ++overlayFrames();
            if (! was)
                repaint(); // (once: the window shows what is behind the display, the overlay's picture over it)
            return;
        }
        if (was)
            gpuDisplay.hide();
    }
    repaint();
}

void OutputMonitor::stopOverlay()
{
    if (gpuDisplay.isShowing())
    {
        gpuDisplay.hide (true); // (it stays a few frames: the repaint below is on screen first)
        repaint();
    }
}

juce::String OutputMonitor::modeName (int m)
{
    switch (m)
    {
        case longView: return tr ("Long view (level over time)");
        case spectrum: return tr ("Spectrum (low frequencies on the left)");
        default: return tr ("Oscilloscope (waveform)");
    }
}

void OutputMonitor::setMode (int newMode)
{
    mode = juce::jlimit (0, modeCount - 1, newMode);
    bands.fill (0.0f);
    repaint();
    if (onModeChanged)
        onModeChanged();
}

void OutputMonitor::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu menu;
        menu.addSectionHeader (tr ("Output display"));
        for (int m = 0; m < modeCount; ++m)
            menu.addItem (modeName (m), true, mode == m, [this, m] { setMode (m); });
        // FL's output panel menu › Oscilloscope › "Stereo" (round 190mv, DF-24; capture 190mv A8)
        menu.addSectionHeader (tr ("Oscilloscope"));
        menu.addItem (tr ("Stereo"), true, stereoScope, [this] {
            stereoScope = ! stereoScope;
            repaint();
            if (onModeChanged)
                onModeChanged(); // (saved with the mode)
        });
        menu.addSeparator();
        // round 190so (issue #294, LYNX extra; also in Settings › LYNX extras)
        menu.addItem (tr ("Peak values on the output meter (LYNX)"), true, toolbarextras::meterValues, [this] {
            workflowextras::setExtra ("toolbar.meterValues", ! toolbarextras::meterValues);
            sideMax.fill (0.0f);
            repaint();
        });
        menu.addItem (tr ("Reset the peak hold and clip light"), [this] {
            sideMax.fill (0.0f);
            held = 0.0f;
            clipMs = holdMs = 0.0;
            sideHeld.fill (0.0f);
            sideClipMs.fill (0.0);
            sideHoldMs.fill (0.0);
            repaint();
        });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
        return;
    }

    // round 190so: a click on the numbers resets them (anywhere else it switches the display, FL's gesture)
    if (e.mods.isLeftButtonDown() && valuesArea().expanded (1.0f, 3.0f).contains (e.position))
    {
        sideMax.fill (0.0f);
        repaint();
        return;
    }
    if (e.mods.isLeftButtonDown())
        setMode ((mode + 1) % modeCount);
}

void OutputMonitor::paint (juce::Graphics& g)
{
    if (gpuDisplay.isShowing())
        return; // (round 190kz: the overlay shows it)
    paintDisplay (g, false);
}

void OutputMonitor::paintDisplay (juce::Graphics& g, bool software)
{
    using namespace theme;
    auto area = getLocalBounds().toFloat();
    g.setColour (colour::bg0);
    g.fillRoundedRectangle (area, radius::md);

    // round 190kn (FL's output panel, DF-23): the left and right peak bars beside the display, -60..0 dB from the left;
    // a side's bar turns red while it clipped recently (FL: "If the bars turn red your project is clipping")
    auto level = [] (float gain) { return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (gain, -60.0f) + 60.0f) / 60.0f); };
    area.removeFromRight (getLocalBounds().toFloat().getRight() - barsArea().getX() + 2.0f);
    // round 190so (issue #294, LYNX extra): the highest peak of each side since a reset, in dBFS, left of its bar (red from
    // 0 dB); the scope gives up that room. FL 2026 shows the level only in the hint bar (live check 190so tb2)
    if (const auto values = valuesArea(); ! values.isEmpty())
    {
        area.removeFromRight (values.getWidth() + 2.0f);
        const auto valueFont = font (px (9.0f), true);
        g.setFont (valueFont);
        for (int side = 0; side < 2; ++side)
        {
            const auto bar = barArea (side);
            const auto gain = sideMax[(std::size_t) side];
            g.setColour (gain >= 0.999f ? colour::meterClip : colour::textPrimary);
            g.drawText (juce::String (widemeter::peakText (gain)), juce::Rectangle<float> (values.getX(), bar.getCentreY() - 6.0f, values.getWidth(), 12.0f),
                        juce::Justification::centredRight, false);
        }
    }
    for (int side = 0; side < 2; ++side)
    {
        const auto bar = barArea (side);
        const auto c = (std::size_t) side;
        g.setColour (colour::bg3);
        g.fillRect (bar);
        const auto filled = bar.withWidth (bar.getWidth() * level (sidePeak[c]));
        if (sideClipMs[c] > 0.0)
            g.setColour (colour::meterClip);
        else
            g.setGradientFill (juce::ColourGradient::horizontal (colour::meterLow, bar.getX() + bar.getWidth() * 0.6f, colour::meterMid, bar.getRight()));
        g.fillRect (filled);
        if (sideHeld[c] > 0.0f)
        {
            g.setColour (sideClipMs[c] > 0.0 ? colour::meterClip : colour::textSecondary);
            g.fillRect (juce::Rectangle<float> (bar.getX() + bar.getWidth() * level (sideHeld[c]) - 1.0f, bar.getY(), 1.0f, bar.getHeight()));
        }
    }

    auto scope = area.reduced (4.0f, 3.0f);
    const auto lineColour = (clipMs > 0.0 ? colour::meterClip : colour::accent).withAlpha (0.9f);

    if (mode == longView) // the level of the last seconds, newest on the right, mirrored around the centre
    {
        g.setColour (colour::border);
        g.drawHorizontalLine ((int) scope.getCentreY(), scope.getX(), scope.getRight());
        const auto columns = juce::jmax (1, (int) scope.getWidth());
        g.setColour (lineColour.withAlpha (0.75f));
        for (int x = 0; x < columns; ++x)
        {
            const auto index = (std::size_t) (x * (int) history.size() / columns);
            const auto h = juce::jmax (0.5f, level (history[index]) * scope.getHeight() * 0.5f);
            g.fillRect (scope.getX() + (float) x, scope.getCentreY() - h, 1.0f, h * 2.0f);
        }
        return;
    }

    if (mode == spectrum) // bars per log-spaced band
    {
        const auto w = scope.getWidth() / (float) bands.size();
        g.setColour (lineColour.withAlpha (0.8f));
        for (std::size_t b = 0; b < bands.size(); ++b)
        {
            const auto h = bands[b] * scope.getHeight();
            g.fillRect (scope.getX() + (float) b * w, scope.getBottom() - h, juce::jmax (1.0f, w - 0.5f), h);
        }
        return;
    }

    // oscilloscope
    g.setColour (colour::border);
    g.drawHorizontalLine ((int) scope.getCentreY(), scope.getX(), scope.getRight());
    wave.clear(); // (round 190kz: the member keeps its storage, no allocation per frame)
    const auto width = juce::jmax (1, (int) scope.getWidth());
    // FL's Stereo (round 190mv, DF-24; capture 190mv A8): the left side's line in the upper half, the right's in the
    // lower half of the same box; off = one line of both
    const auto addLine = [&] (float mid, float half, int side) {
        for (int x = 0; x < width; ++x)
        {
            const auto index = (std::size_t) (x * (int) samples.size() / width);
            const auto v = side == 0 ? samples[index] : side == 1 ? samples[index] + sideSamples[index] : samples[index] - sideSamples[index];
            const auto y = mid - juce::jlimit (-1.0f, 1.0f, v) * half;
            if (x == 0)
                wave.startNewSubPath (scope.getX(), y);
            else
                wave.lineTo (scope.getX() + (float) x, y);
        }
    };
    if (stereoScope)
    {
        addLine (scope.getY() + scope.getHeight() * 0.25f, scope.getHeight() * 0.23f, 1);
        addLine (scope.getY() + scope.getHeight() * 0.75f, scope.getHeight() * 0.23f, 2);
    }
    else
        addLine (scope.getCentreY(), scope.getHeight() * 0.47f, 0);

    const auto stroke = juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    // round 174e2: the same stroke drawn by the software renderer into a small image, then the image to the window.
    // Direct2D builds and tessellates a new path geometry (and stroke style) for every strokePath: at the display's
    // rate that was the toolbar's biggest cost. LYNX_SCOPE_IMAGE=0: the direct stroke, for comparisons.
    static const bool viaImage = [] {
        const auto* v = std::getenv ("LYNX_SCOPE_IMAGE");
        return v == nullptr || juce::String (v) != "0";
    }();
    if (! viaImage || software) // (software: the overlay's picture, already drawn by the CPU)
    {
        g.setColour (lineColour);
        g.strokePath (wave, stroke);
        return;
    }
    const auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto box = scope.expanded (2.0f).getSmallestIntegerContainer();
    const auto w = juce::jmax (1, juce::roundToInt ((float) box.getWidth() * scale)), h = juce::jmax (1, juce::roundToInt ((float) box.getHeight() * scale));
    if (scopeImage.getWidth() != w || scopeImage.getHeight() != h)
        scopeImage = juce::Image (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
    else
        scopeImage.clear (scopeImage.getBounds());
    {
        juce::Graphics ig (scopeImage);
        ig.addTransform (juce::AffineTransform::translation ((float) -box.getX(), (float) -box.getY()).scaled (scale));
        ig.setColour (lineColour);
        ig.strokePath (wave, stroke);
    }
    // into a persistent window-type image (drawing the software image itself would convert it to a new GPU bitmap on
    // every frame): a write marks it for a small upload of these few pixels
    if (scopeNative.getWidth() != w || scopeNative.getHeight() != h)
        scopeNative = juce::Image (juce::Image::ARGB, w, h, true);
    {
        const juce::Image::BitmapData from (scopeImage, juce::Image::BitmapData::readOnly);
        juce::Image::BitmapData to (scopeNative, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y)
            std::memcpy (to.getLinePointer (y), from.getLinePointer (y), (std::size_t) w * (std::size_t) from.pixelStride);
    }
    g.setColour (juce::Colours::black);
    g.drawImage (scopeNative, box.toFloat());
}

ui::Hint OutputMonitor::hintAt (juce::Point<int> p)
{
    ui::Hint h;
    h.hasMenu = true;
    const auto bars = barsArea();
    if (valuesArea().expanded (1.0f, 3.0f).contains (p.toFloat())) // (round 190so)
    {
        h.text = tr ("Highest peak of each side since a reset, in dBFS (LYNX)  [LMB] reset");
        return h;
    }
    if (bars.expanded (1.0f, 2.0f).contains (p.toFloat())) // FL: the level at the pointer's position on the peak meter
    {
        const auto x01 = juce::jlimit (0.0f, 1.0f, ((float) p.x + 0.5f - bars.getX()) / juce::jmax (1.0f, bars.getWidth()));
        h.text = tr ("Output peak meter, left and right (a bar turns red when that side clipped). The value is the level at the pointer");
        // (FL 2026 hovering its output meter: "Peak meter (master)  -7.19dB 0.44", details190kn raw/f07)
        const auto db = levelAt (x01);
        h.value = juce::String (db, 2) + " dB  " + juce::String (juce::Decibels::decibelsToGain (db), 2);
        return h;
    }
    h.text = tr ("Output: {0} and the peak level of what you hear (the meter's top turns red when it clipped)  [LMB] next display  [RMB] display menu",
                 { modeName (mode).toLowerCase() });
    h.value = held <= 1.0e-5f ? juce::String ("-inf dB") : juce::String (juce::Decibels::gainToDecibels (held), 1) + " dB";
    return h;
}

juce::Rectangle<float> OutputMonitor::barsArea() const
{
    // FL keeps its bars beside the scope (about as wide as the scope); here the right 40 % of the panel, 2 bars with a
    // 1 px gap, centred on the panel's height
    auto area = getLocalBounds().toFloat().reduced (3.0f, 4.0f);
    const auto w = juce::jlimit (24.0f, 90.0f, std::round (area.getWidth() * 0.4f));
    const auto h = juce::jmin (area.getHeight(), 21.0f);
    return area.removeFromRight (w).withSizeKeepingCentre (w, h);
}

juce::Rectangle<float> OutputMonitor::valuesArea() const
{
    if (! toolbarextras::meterValues || getWidth() < 70)
        return {};
    const auto bars = barsArea();
    return { bars.getX() - 28.0f, bars.getY(), 26.0f, bars.getHeight() };
}

juce::Rectangle<float> OutputMonitor::barArea (int side) const
{
    const auto bars = barsArea();
    const auto each = std::floor ((bars.getHeight() - 1.0f) / 2.0f);
    return side == 0 ? bars.withHeight (each) : bars.withTrimmedTop (bars.getHeight() - each);
}

float OutputMonitor::levelAt (float x01) noexcept
{
    return -60.0f + 60.0f * juce::jlimit (0.0f, 1.0f, x01);
}

void OutputMonitor::setScopeSidesForShot (float leftPhase, float rightPhase)
{
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        const auto t = (float) i / (float) samples.size() * juce::MathConstants<float>::twoPi * 6.0f;
        const auto l = 0.45f * std::sin (t + leftPhase), r = 0.3f * std::sin (1.5f * t + rightPhase);
        samples[i] = 0.5f * (l + r);
        sideSamples[i] = 0.5f * (l - r);
    }
    repaint();
}

void OutputMonitor::setSidesForShot (float left, float right, bool clipLeft, bool clipRight)
{
    sidePeak = { left, right };
    sideHeld = { juce::jmin (1.0f, left * 1.12f), juce::jmin (1.0f, right * 1.12f) };
    sideClipMs = { clipLeft ? 2000.0 : 0.0, clipRight ? 2000.0 : 0.0 };
    sideMax = { clipLeft ? 1.0f : juce::jmin (1.0f, left * 1.12f), clipRight ? 1.0f : juce::jmin (1.0f, right * 1.12f) }; // (round 190so)
    repaint();
}

// --- customize -------------------------------------------------------------------------------------

CustomizePanel::CustomizePanel (const toolbarlayout::Layout& l) : CustomizePanel (Host {}, 0)
{
    layout = l;
    host.layout = [this] { return layout; };
    host.setLayout = [this] (const toolbarlayout::Layout& changedLayout) {
        layout = changedLayout;
        if (onChange)
            onChange (layout);
    };
    refresh();
}

CustomizePanel::CustomizePanel (Host h, int startTab) : host (std::move (h))
{
    using toolbarlayout::Group;
    setWantsKeyboardFocus (true);
    if (host.layout)
        layout = host.layout();

    const char* tabNames[] { TR_NOOP ("Toolbar"), TR_NOOP ("Pinned actions"), TR_NOOP ("Track header"), TR_NOOP ("Menus") };
    for (int i = 0; i < tabCount; ++i)
    {
        auto& b = tabButtons[(std::size_t) i];
        b.setButtonText (tr (tabNames[i]));
        b.setClickingTogglesState (false);
        // (round 190zx, issue #525: the tabs stand 4 px apart, so none is joined to another; marked "connected" on both
        // sides they lost the theme's rounded corners that every other button has)
        b.setConnectedEdges (0);
        b.onClick = [this, i] { showTab (i); };
        addAndMakeVisible (b);
    }

    // --- Toolbar ---
    presetBox.onChange = [this] {
        const auto id = presetBox.getSelectedId();
        if (id <= 0)
            return;
        if (id <= toolbarlayout::presetCount)
        {
            auto l = toolbarlayout::applyPreset (layout, (toolbarlayout::Preset) (id - 1));
            l.visible = true;
            layout = l;
        }
        else if (host.presets)
        {
            const auto presets = host.presets();
            const auto index = id - 1 - toolbarlayout::presetCount;
            if (! juce::isPositiveAndBelow (index, (int) presets.size()))
                return;
            layout = toolbarlayout::applyUserPreset (layout, presets[(std::size_t) index]);
        }
        rebuild();
        changed();
    };
    saveAsButton.setButtonText (tr ("Save preset as..."));
    updateButton.setButtonText (tr ("Update"));
    renameButton.setButtonText (tr ("Rename..."));
    deleteButton.setButtonText (tr ("Delete preset"));
    const auto userIndex = [this] { return presetBox.getSelectedId() - 1 - toolbarlayout::presetCount; };
    saveAsButton.onClick = [this] {
        if (host.saveAs)
            host.saveAs ([safe = juce::Component::SafePointer<CustomizePanel> (this)] {
                if (safe != nullptr)
                    safe->refreshPresetBox();
            });
    };
    updateButton.onClick = [this, userIndex] {
        if (host.updatePreset && userIndex() >= 0)
            host.updatePreset (userIndex());
        refreshPresetBox();
    };
    renameButton.onClick = [this, userIndex] {
        if (host.renamePreset && userIndex() >= 0)
            host.renamePreset (userIndex(), [safe = juce::Component::SafePointer<CustomizePanel> (this)] {
                if (safe != nullptr)
                    safe->refreshPresetBox();
            });
    };
    deleteButton.onClick = [this, userIndex] {
        if (host.deletePreset && userIndex() >= 0)
            host.deletePreset (userIndex());
        refreshPresetBox();
    };
    ui::setHint (saveAsButton, tr ("Saves the toolbar as it is now under a name (FL's \"Save preset as...\"): panels, order, widths, One row, Grouped, icon size and pinned actions"));
    ui::setHint (updateButton, tr ("Saves the toolbar as it is now into the chosen preset of yours"));

    upButton.setButtonText (tr ("Move up"));
    downButton.setButtonText (tr ("Move down"));
    resetButton.setButtonText (tr ("Reset to default"));
    upButton.onClick = [this] { move (-1); };
    downButton.onClick = [this] { move (1); };
    resetButton.onClick = [this] {
        auto d = toolbarlayout::Layout::makeDefault();
        d.keepPinsOf (layout); // (the pinned actions are the user's: Unpin removes them)
        d.uiScale = layout.uiScale;
        const auto before = layout;
        layout = d;
        rebuild();
        changed();
        // round 190wt (audit W3 UX-customize-D01): a reset acted at once with no way back; the notice undoes it
        ui::notify ({ ui::Notice::Kind::done, tr ("The toolbar is back to its default layout."), {}, tr ("Undo"),
                      [safe = juce::Component::SafePointer<CustomizePanel> (this), before] {
                          if (safe == nullptr)
                              return;
                          safe->layout = before;
                          safe->rebuild();
                          safe->changed();
                      },
                      10000, "toolbar.reset" });
    };
    oneRowSwitch.setButtonText (tr ("One row (FL single line)"));
    groupedSwitch.setButtonText (tr ("Grouped look (framed panels, steady spacing)"));
    separatorsSwitch.setButtonText (tr ("Separators"));
    oneRowSwitch.onClick = [this] { layout.oneRow = oneRowSwitch.getToggleState(); changed(); };
    groupedSwitch.onClick = [this] { layout.grouped = groupedSwitch.getToggleState(); changed(); };
    separatorsSwitch.onClick = [this] { layout.separators = separatorsSwitch.getToggleState(); changed(); };

    iconSizeBox.addItem (tr ("Small icons"), 1);
    iconSizeBox.addItem (tr ("Medium icons"), 2);
    iconSizeBox.addItem (tr ("Large icons"), 3);
    iconSizeBox.onChange = [this] {
        layout.iconSize = (toolbarlayout::IconSize) (iconSizeBox.getSelectedId() - 1);
        changed();
    };
    for (auto percent : toolbarlayout::uiScales)
        scaleBox.addItem (juce::String (percent) + "%", percent);
    scaleBox.onChange = [this] {
        layout.uiScale = toolbarlayout::clampScale (scaleBox.getSelectedId());
        changed();
    };
    ui::setHint (iconSizeBox, tr ("Size of the toolbar icons and of the editors' tool icons (Piano Roll, Playlist)"));
    ui::setHint (scaleBox, tr ("Scales the whole interface: text, icons and windows. Useful on high-resolution screens"));

    // --- Pinned actions ---
    pinPlaceBox.addItem (tr ("In their own row under the toolbar"), 1);
    pinPlaceBox.addItem (tr ("As a toolbar panel (Pinned actions)"), 2);
    pinPlaceBox.onChange = [this] {
        layout.setShown (Group::pinned, pinPlaceBox.getSelectedId() == 2);
        changed();
        rebuild();
    };
    pinAddButton.setButtonText (tr ("Add..."));
    pinRenameButton.setButtonText (tr ("Name and info..."));
    pinUpButton.setButtonText (tr ("Move up"));
    pinDownButton.setButtonText (tr ("Move down"));
    pinRemoveButton.setButtonText (tr ("Unpin"));
    pinBar.setAutoHide (false);
    pinBar.addListener (this); // (issue #460)
    pinAddButton.onClick = [this] {
        if (host.openPalette)
            host.openPalette();
    };
    ui::setHint (pinAddButton, tr ("Opens the command palette: the action you pick (Enter or a double click) is pinned")); // (issue #413, round 190vm)
    pinRenameButton.onClick = [this] {
        if (host.renamePin && juce::isPositiveAndBelow (selectedPin, (int) layout.pins.size()))
            host.renamePin (selectedPin);
    };
    const auto movePin = [this] (int delta) {
        const auto to = selectedPin + delta;
        if (! juce::isPositiveAndBelow (selectedPin, (int) layout.pins.size()) || ! juce::isPositiveAndBelow (to, (int) layout.pins.size()))
            return;
        std::swap (layout.pins[(std::size_t) selectedPin], layout.pins[(std::size_t) to]);
        changed();
        selectPin (to); // (issue #460: and keeps it in view)
    };
    pinUpButton.onClick = [movePin] { movePin (-1); };
    pinDownButton.onClick = [movePin] { movePin (1); };
    pinRemoveButton.onClick = [this] {
        if (! juce::isPositiveAndBelow (selectedPin, (int) layout.pins.size()))
            return;
        layout.pins.erase (layout.pins.begin() + selectedPin);
        changed();
        selectPin (juce::jmax (0, juce::jmin (selectedPin, (int) layout.pins.size() - 1)));
    };

    // --- Track header ---
    for (int i = 0; i < trackheader::elementCount; ++i)
    {
        auto& c = headerChecks[(std::size_t) i];
        c.setButtonText (tr (trackheader::elementName ((trackheader::Element) i)));
        c.onClick = [this, i] {
            trackheader::current().setShown ((trackheader::Element) i, headerChecks[(std::size_t) i].getToggleState());
            if (host.headerChanged)
                host.headerChanged();
        };
    }
    insertsSwitch.setButtonText (tr ("Insert effects (a column of the track's effects)"));
    metersSwitch.setButtonText (tr ("Wide track meters with the dB scale (LYNX)"));
    roomSwitch.setButtonText (tr ("Wide linked track headers show an I/O column (LYNX)"));
    const std::pair<juce::ToggleButton*, const char*> switches[] { { &insertsSwitch, "playlist.trackInserts" }, { &metersSwitch, "playlist.wideMeters" },
                                                                    { &roomSwitch, "playlist.headerRoom" } };
    // issue #476 (round 190wm): the I/O column's one-click way to the Mixer routing (off: a plain click selects the track)
    ioClickSwitch.setButtonText (tr ("A click on the I/O column opens the Mixer routing (LYNX)"));
    ioClickSwitch.onClick = [this] {
        if (host.setExtra)
            host.setExtra ("playlist.ioOneClick", ioClickSwitch.getToggleState());
        if (host.headerChanged)
            host.headerChanged();
    };
    for (const auto& [button, id] : switches)
        button->onClick = [this, b = button, id] {
            if (host.setExtra)
                host.setExtra (id, b->getToggleState());
            if (host.headerChanged)
                host.headerChanged();
        };
    volumeAsBox.addItem (tr ("Volume as a fader (under the name)"), 1);
    volumeAsBox.addItem (tr ("Volume as a knob (beside the pan knob)"), 2);
    volumeAsBox.onChange = [this] {
        trackheader::current().volumeKnob = volumeAsBox.getSelectedId() == 2;
        if (host.headerChanged)
            host.headerChanged();
    };
    headerDefaultButton.setButtonText (tr ("Default (as before)"));
    headerDefaultButton.onClick = [this] {
        trackheader::current() = {};
        refreshHeader();
        if (host.headerChanged)
            host.headerChanged();
    };

    for (auto* c : std::initializer_list<juce::Component*> { &presetBox, &saveAsButton, &updateButton, &renameButton, &deleteButton, &upButton, &downButton,
                                                             &resetButton, &oneRowSwitch, &groupedSwitch, &separatorsSwitch, &iconSizeBox, &scaleBox,
                                                             &pinPlaceBox, &pinAddButton, &pinRenameButton, &pinUpButton, &pinDownButton, &pinRemoveButton,
                                                             &pinBar, &insertsSwitch, &metersSwitch, &roomSwitch, &ioClickSwitch, &volumeAsBox, &headerDefaultButton })
        addChildComponent (c);
    for (auto& c : headerChecks)
        addChildComponent (c);
    // --- Menus (round 190tr, #300): its menus are built the first time the tab shows ---
    menuPage = std::make_unique<MenuEditorPage> (host.menus);
    menuPage->setComponentID ("customize.menus");
    addChildComponent (*menuPage);

    rebuild();
    // the size: the tallest page (the Toolbar page's list), at most what the screen has (fitContentToScreen)
    setSize (640, 12 + 30 + 12 + 2 * 30 + 12 + 20 + (toolbarlayout::groupCount + 1) * rowHeight + 12 + 3 * 24 + 8 + 30 + 12 + 30 + 16);
    showTab (juce::jlimit (0, tabCount - 1, startTab));
}

juce::String CustomizePanel::pinKeysOf (const std::string& id)
{
    // (round 190xm, #425: asked once per pin, not on every paint; a pin of a menu item builds its menu)
    for (const auto& [pin, keys] : pinKeyCache)
        if (pin == id)
            return keys;
    pinKeyCache.push_back ({ id, host.pinKeys != nullptr ? host.pinKeys (id) : juce::String() });
    return pinKeyCache.back().second;
}

juce::String CustomizePanel::pinPlaceOf (const std::string& id)
{
    for (const auto& [pin, place] : pinPlaceCache)
        if (pin == id)
            return place;
    pinPlaceCache.push_back ({ id, host.pinPlace != nullptr ? host.pinPlace (id) : juce::String() });
    return pinPlaceCache.back().second;
}

void CustomizePanel::refresh()
{
    if (host.layout)
        layout = host.layout();
    pinKeyCache.clear(); // (round 190xm: the shortcuts may have changed too)
    pinPlaceCache.clear();
    rebuild();
}

void CustomizePanel::showTab (int t)
{
    tab = t;
    hoverRow = -1; // (round 190xt)
    for (int i = 0; i < tabCount; ++i)
        tabButtons[(std::size_t) i].setToggleState (i == tab, juce::dontSendNotification);
    const auto on = [this] (std::initializer_list<juce::Component*> parts, int page) {
        for (auto* c : parts)
            c->setVisible (tab == page);
    };
    on ({ &presetBox, &saveAsButton, &updateButton, &renameButton, &deleteButton, &upButton, &downButton, &resetButton, &oneRowSwitch, &groupedSwitch,
          &separatorsSwitch, &iconSizeBox, &scaleBox },
        0);
    for (auto* c : checks)
        c->setVisible (tab == 0);
    for (int i = 0; i < widthBoxes.size(); ++i)
        widthBoxes[i]->setVisible (tab == 0 && i < (int) layout.entries.size() && toolbarlayout::resizable (layout.entries[(std::size_t) i].group));
    on ({ &pinPlaceBox, &pinAddButton, &pinRenameButton, &pinUpButton, &pinDownButton, &pinRemoveButton }, 1);
    pinBar.setVisible (tab == 1 && (int) layout.pins.size() > pinRowsShown()); // (issue #460)
    on ({ &insertsSwitch, &metersSwitch, &roomSwitch, &ioClickSwitch, &volumeAsBox, &headerDefaultButton }, 2);
    for (auto& c : headerChecks)
        c.setVisible (tab == 2);
    if (tab == 2)
        refreshHeader();
    if (menuPage != nullptr)
        menuPage->setVisible (tab == 3);
    resized();
    repaint();
}

juce::Rectangle<int> CustomizePanel::pageArea() const { return getLocalBounds().reduced (16, 12).withTrimmedTop (30 + 12); }

juce::Rectangle<int> CustomizePanel::listArea() const
{
    auto r = pageArea().withTrimmedTop (2 * 30 + 12 + 20);
    return r.withHeight ((toolbarlayout::groupCount + 1) * rowHeight).withTrimmedRight (150); // (issue #553: "Name and info..." in every language)
}

// Round 193b: this text had two lines and no more; with Windows' font its end was cut in nl, de, pl and pt-BR ("...")
static juce::String pinNoteText()
{
    return tr ("Right-click a row of the command palette › Pin to toolbar. Pinned actions show in a row under the toolbar while any is pinned, or in the Pinned actions panel. Toolbar presets keep them.");
}
void CustomizePanel::layoutPinNote (float stretch)
{
    pinNoteColour = theme::colour::textSecondary;
    juce::AttributedString text;
    text.setJustification (juce::Justification::topLeft);
    text.setWordWrap (juce::AttributedString::byWord);
    text.append (pinNoteText(), theme::font (theme::type::small, true).withHorizontalScale (stretch), pinNoteColour);
    pinNote = {};
    pinNoteWidth = pageArea().getWidth();
    pinNote.createLayout (text, (float) juce::jmax (100, pinNoteWidth));
}
int CustomizePanel::pinNoteHeight() const { return juce::jmax (36, (int) std::ceil (pinNote.getHeight())); }
CustomizePanel::PinNote CustomizePanel::pinNoteForCheck (float stretch)
{
    layoutPinNote (stretch);
    resized();
    PinNote n;
    int drawn = 0;
    for (const auto& line : pinNote)
        for (const auto* run : line.runs)
            drawn += run->glyphs.size();
    n.lines = pinNote.getNumLines();
    n.bottom = pageArea().getY() + (int) std::ceil (pinNote.getHeight());
    n.next = pinPlaceBox.getY();
    n.whole = drawn >= pinNoteText().removeCharacters (" ").length() && pinNote.getHeight() > 0.0f;
    return n;
}
juce::Rectangle<int> CustomizePanel::pinListArea() const
{
    // issue #460 (round 190wc): every row the page has room for (it was 12 at most, with more room below), whole rows
    auto r = pageArea().withTrimmedTop (pinNoteHeight() + 4 + 30 + 24);
    return r.withHeight (juce::jmax (3, (r.getHeight() - 8) / rowHeight) * rowHeight).withTrimmedRight (150); // (issue #553: "Name and info..." in every language)
}

int CustomizePanel::pinRowsShown() const { return juce::jmax (1, pinListArea().getHeight() / rowHeight); }

void CustomizePanel::scrollPinsTo (int first)
{
    const auto most = juce::jmax (0, (int) layout.pins.size() - pinRowsShown());
    first = juce::jlimit (0, most, first);
    auto list = pinListArea();
    pinBar.setBounds (list.removeFromRight (10).reduced (0, 2));
    pinBar.setRangeLimits (0.0, (double) juce::jmax ((int) layout.pins.size(), pinRowsShown()), juce::dontSendNotification);
    pinBar.setCurrentRange ((double) first, (double) pinRowsShown(), juce::dontSendNotification);
    pinBar.setVisible (tab == 1 && most > 0);
    if (first != pinScroll)
    {
        pinScroll = first;
        repaint (pinListArea());
    }
}

void CustomizePanel::selectPin (int index)
{
    if (layout.pins.empty())
        index = 0;
    selectedPin = juce::jlimit (0, juce::jmax (0, (int) layout.pins.size() - 1), index);
    // the selected row stays in view (Move up / down, the arrow keys, Unpin)
    if (selectedPin < pinScroll)
        scrollPinsTo (selectedPin);
    else if (selectedPin >= pinScroll + pinRowsShown())
        scrollPinsTo (selectedPin - pinRowsShown() + 1);
    else
        scrollPinsTo (pinScroll);
    refreshPins();
}

void CustomizePanel::refreshPresetBox()
{
    presetBox.clear (juce::dontSendNotification);
    for (int p = 0; p < toolbarlayout::presetCount; ++p)
        presetBox.addItem (tr (toolbarlayout::presetName ((toolbarlayout::Preset) p)), p + 1);
    const auto presets = host.presets ? host.presets() : std::vector<toolbarlayout::UserPreset>();
    if (! presets.empty())
    {
        presetBox.addSeparator();
        presetBox.addSectionHeading (tr ("User presets"));
        for (int i = 0; i < (int) presets.size(); ++i)
            presetBox.addItem (lynx::utf8text::toJuce (presets[(std::size_t) i].name), toolbarlayout::presetCount + 1 + i);
    }
    const auto mine = toolbarlayout::matchingUserPreset (presets, layout);
    const auto factory = toolbarlayout::matchingPreset (layout);
    if (mine >= 0)
        presetBox.setSelectedId (toolbarlayout::presetCount + 1 + mine, juce::dontSendNotification);
    else if (factory < toolbarlayout::presetCount)
        presetBox.setSelectedId (factory + 1, juce::dontSendNotification);
    else
        presetBox.setText (tr ("(your own layout, not saved)"), juce::dontSendNotification);
    updateButton.setEnabled (mine < 0 && presetBox.getSelectedId() > toolbarlayout::presetCount);
    renameButton.setEnabled (mine >= 0);
    deleteButton.setEnabled (mine >= 0);
}

void CustomizePanel::rebuild()
{
    using toolbarlayout::Group;
    checks.clear();
    widthBoxes.clear();
    for (const auto& entry : layout.entries)
    {
        const auto group = entry.group;
        auto* check = checks.add (new juce::ToggleButton (tr (toolbarlayout::groupName (group))));
        check->setToggleState (entry.shown, juce::dontSendNotification);
        check->onClick = [this, group, check] {
            layout.setShown (group, check->getToggleState());
            layout.visible = true;
            select (group);
            changed();
        };
        addChildComponent (check);
        auto* box = widthBoxes.add (new juce::ComboBox());
        box->addItem (tr ("Auto"), 1);
        const auto w = layout.widthOf (group);
        for (const auto px : { 80, 120, 160, 200, 240, 300, 400 })
            box->addItem (juce::String (px) + " px", px);
        if (w > 0 && box->indexOfItemId (w) < 0)
            box->addItem (juce::String (w) + " px", w);
        box->setSelectedId (w > 0 ? w : 1, juce::dontSendNotification);
        box->onChange = [this, group, box] {
            layout.setWidth (group, box->getSelectedId() <= 1 ? 0 : box->getSelectedId());
            changed();
        };
        ui::setHint (*box, tr ("The panel's width: Auto (the toolbar sizes it) or a width of yours; the toolbar's edit mode drags it at the panel's right edge"));
        addChildComponent (box);
    }
    iconSizeBox.setSelectedId ((int) layout.iconSize + 1, juce::dontSendNotification);
    if (scaleBox.indexOfItemId (layout.uiScale) < 0)
        scaleBox.addItem (juce::String (layout.uiScale) + "%", layout.uiScale);
    scaleBox.setSelectedId (layout.uiScale, juce::dontSendNotification);
    oneRowSwitch.setToggleState (layout.oneRow, juce::dontSendNotification);
    groupedSwitch.setToggleState (layout.grouped, juce::dontSendNotification);
    separatorsSwitch.setToggleState (layout.separators, juce::dontSendNotification);
    pinPlaceBox.setSelectedId (layout.isShown (Group::pinned) ? 2 : 1, juce::dontSendNotification);
    refreshPresetBox();
    refreshPins();
    showTab (tab);
}

void CustomizePanel::refreshPins()
{
    scrollPinsTo (pinScroll); // (issue #460: the pins may be fewer or more now)
    const auto any = ! layout.pins.empty();
    for (auto* b : { &pinRenameButton, &pinRemoveButton })
        b->setEnabled (any && host.renamePin != nullptr);
    pinRemoveButton.setEnabled (any);
    pinUpButton.setEnabled (any && selectedPin > 0);
    pinDownButton.setEnabled (any && selectedPin + 1 < (int) layout.pins.size());
    repaint();
}

void CustomizePanel::refreshHeader()
{
    const auto& h = trackheader::current();
    for (int i = 0; i < trackheader::elementCount; ++i)
        headerChecks[(std::size_t) i].setToggleState (h.isShown ((trackheader::Element) i), juce::dontSendNotification);
    volumeAsBox.setSelectedId (h.volumeKnob ? 2 : 1, juce::dontSendNotification);
    insertsSwitch.setToggleState (host.extraOn && host.extraOn ("playlist.trackInserts"), juce::dontSendNotification);
    metersSwitch.setToggleState (host.extraOn && host.extraOn ("playlist.wideMeters"), juce::dontSendNotification);
    roomSwitch.setToggleState (host.extraOn && host.extraOn ("playlist.headerRoom"), juce::dontSendNotification);
    ioClickSwitch.setToggleState (host.extraOn && host.extraOn ("playlist.ioOneClick"), juce::dontSendNotification); // (issue #476)
}

void CustomizePanel::select (toolbarlayout::Group g)
{
    selected = g;
    const auto at = layout.indexOf (g);
    upButton.setEnabled (at > 0);
    downButton.setEnabled (at >= 0 && at < (int) layout.entries.size() - 1);
    repaint();
}

void CustomizePanel::changed()
{
    if (host.setLayout)
        host.setLayout (layout);
    refreshPresetBox();
}

void CustomizePanel::move (int delta)
{
    if (layout.move (selected, delta))
    {
        rebuild();
        select (selected);
        changed();
    }
}

void CustomizePanel::resized()
{
    auto tabs = getLocalBounds().reduced (16, 12).removeFromTop (30);
    for (auto& b : tabButtons)
    {
        const auto w = juce::roundToInt (textcache::stringWidth (theme::font (theme::type::body), b.getButtonText())) + 32;
        b.setBounds (tabs.removeFromLeft (w));
        tabs.removeFromLeft (4);
    }
    auto page = pageArea();
    // Toolbar: the preset box over its buttons (each as wide as its text: the longest translations fit, 190ss review 1)
    {
        auto r = page;
        auto row = r.removeFromTop (30).reduced (0, 2);
        row.removeFromLeft (70);
        presetBox.setBounds (row.withWidth (juce::jmin (row.getWidth(), 360)));
        row = r.removeFromTop (30).reduced (0, 2);
        row.removeFromLeft (70);
        for (auto* b : { &saveAsButton, &updateButton, &renameButton, &deleteButton })
        {
            const auto w = juce::jmin (row.getWidth(), b->getBestWidthForHeight (row.getHeight()) + 12);
            b->setBounds (row.removeFromLeft (w));
            row.removeFromLeft (6);
        }
        auto list = listArea();
        list.removeFromTop (rowHeight); // the fixed first row: the menu and the hint bar
        for (int i = 0; i < checks.size(); ++i)
        {
            auto line = list.removeFromTop (rowHeight);
            widthBoxes[i]->setBounds (line.removeFromRight (100).reduced (2, 2));
            checks[i]->setBounds (line.reduced (8, 1));
        }
        auto side = listArea().withLeft (listArea().getRight() + 12).withRight (page.getRight()).withTrimmedTop (rowHeight);
        upButton.setBounds (side.removeFromTop (28));
        side.removeFromTop (6);
        downButton.setBounds (side.removeFromTop (28));
        auto bottom = page.withTop (listArea().getBottom() + 12);
        for (auto* t : { &oneRowSwitch, &groupedSwitch, &separatorsSwitch })
            t->setBounds (bottom.removeFromTop (24));
        bottom.removeFromTop (8);
        auto sizes = bottom.removeFromTop (30).reduced (0, 2);
        sizes.removeFromLeft (100);
        iconSizeBox.setBounds (sizes.removeFromLeft (150));
        sizes.removeFromLeft (130);
        scaleBox.setBounds (sizes.removeFromLeft (110));
        bottom.removeFromTop (12);
        resetButton.setBounds (bottom.removeFromTop (28).removeFromLeft (180));
    }
    // Pinned actions
    if (pinNote.getNumLines() == 0 || pinNoteWidth != page.getWidth())
        layoutPinNote();
    {
        auto r = page.withTrimmedTop (pinNoteHeight() + 4);
        auto row = r.removeFromTop (30).reduced (0, 2);
        row.removeFromLeft (130);
        pinPlaceBox.setBounds (row.withWidth (juce::jmin (row.getWidth(), 340)));
        auto side = pinListArea().withLeft (pinListArea().getRight() + 12).withRight (page.getRight());
        for (auto* b : { &pinAddButton, &pinRenameButton, &pinUpButton, &pinDownButton, &pinRemoveButton })
        {
            b->setBounds (side.removeFromTop (28));
            side.removeFromTop (6);
        }
        scrollPinsTo (pinScroll); // (issue #460: the bar and the scroll follow the list's height)
    }
    // Track header
    {
        auto r = page.withTrimmedTop (40);
        for (auto& c : headerChecks)
            c.setBounds (r.removeFromTop (26));
        r.removeFromTop (8);
        auto row = r.removeFromTop (30).reduced (0, 2);
        volumeAsBox.setBounds (row.withWidth (juce::jmin (row.getWidth(), 340)));
        r.removeFromTop (10);
        for (auto* t : { &insertsSwitch, &metersSwitch, &roomSwitch, &ioClickSwitch })
            t->setBounds (r.removeFromTop (26));
        r.removeFromTop (12);
        headerDefaultButton.setBounds (r.removeFromTop (28).removeFromLeft (200));
    }
    // Menus
    if (menuPage != nullptr)
        menuPage->setBounds (page);
    select (selected);
}

void CustomizePanel::paint (juce::Graphics& g)
{
    using namespace theme;
    g.fillAll (colour::bg2);
    g.setColour (colour::border);
    g.fillRect (16, 12 + 30 + 4, getWidth() - 32, 1);
    auto page = pageArea();
    g.setFont (font (type::small, true));
    g.setColour (colour::textSecondary);
    if (tab == 0)
    {
        g.drawText (tr ("Preset"), page.withHeight (30), juce::Justification::centredLeft);
        g.drawText (tr ("Panels, left to right (uncheck to hide):"), page.withTrimmedTop (2 * 30 + 12).withHeight (20), juce::Justification::centredLeft);
        g.drawText (tr ("Width"), listArea().withTrimmedTop (-20).withHeight (20).withTrimmedLeft (listArea().getWidth() - 98), juce::Justification::centredLeft);
        auto list = listArea();
        g.setColour (colour::bg1);
        g.fillRoundedRectangle (list.toFloat(), radius::md);
        auto first = list.removeFromTop (rowHeight).reduced (8, 1);
        g.setFont (font (type::body));
        g.setColour (colour::textDisabled);
        g.drawText (tr ("Menu and hint bar (always first)"), first.withTrimmedLeft (28), juce::Justification::centredLeft);
        if (layout.hintWidth > 0)
            g.drawText (juce::String (layout.hintWidth) + " px", first.withTrimmedLeft (first.getWidth() - 92), juce::Justification::centredLeft);
        if (hoverRow >= 0 && hoverRow < (int) layout.entries.size() && hoverRow != layout.indexOf (selected)) // (round 190xt: hover tint)
        {
            g.setColour (colour::textPrimary.withAlpha (0.06f));
            g.fillRoundedRectangle (list.withY (list.getY() + hoverRow * rowHeight).withHeight (rowHeight).reduced (2).toFloat(), radius::md);
        }
        if (const auto at = layout.indexOf (selected); at >= 0)
        {
            g.setColour (colour::accent.withAlpha (theme::alpha::wash));
            g.fillRoundedRectangle (list.withY (list.getY() + at * rowHeight).withHeight (rowHeight).reduced (2).toFloat(), radius::md);
        }
        auto bottom = page.withTop (listArea().getBottom() + 12 + 3 * 24 + 8);
        g.setColour (colour::textSecondary);
        g.setFont (font (type::small, true));
        auto sizes = bottom.removeFromTop (30);
        g.drawText (tr ("Icon size"), sizes.withWidth (96), juce::Justification::centredLeft);
        g.drawText (tr ("Interface size"), sizes.withTrimmedLeft (100 + 150 + 6).withWidth (122), juce::Justification::centredLeft);
    }
    else if (tab == 1)
    {
        if (pinNoteColour != colour::textSecondary) // (another theme)
            layoutPinNote();
        pinNote.draw (g, page.withHeight (pinNoteHeight()).toFloat());
        g.setColour (colour::textSecondary);
        g.drawText (tr ("Show them"), page.withTrimmedTop (pinNoteHeight() + 4).withHeight (30), juce::Justification::centredLeft);
        auto list = pinListArea();
        g.setColour (colour::bg1);
        g.fillRoundedRectangle (list.toFloat(), radius::md);
        g.setFont (font (type::body));
        if (layout.pins.empty())
        {
            g.setColour (colour::textDisabled);
            g.drawFittedText (tr ("Nothing pinned yet"), list, juce::Justification::centred, 1);
        }
        // issue #460 (round 190wc): the rows from pinScroll on; room for the scroll bar while it shows
        if (pinBar.isVisible())
            list.removeFromRight (12);
        for (int i = pinScroll; i < (int) layout.pins.size() && (i - pinScroll + 1) * rowHeight <= list.getHeight(); ++i)
        {
            const auto row = list.withY (list.getY() + (i - pinScroll) * rowHeight).withHeight (rowHeight);
            if (i == hoverRow && i != selectedPin) // (round 190xt: hover tint)
            {
                g.setColour (colour::textPrimary.withAlpha (0.06f));
                g.fillRoundedRectangle (row.reduced (2).toFloat(), radius::md);
            }
            if (i == selectedPin)
            {
                g.setColour (colour::accent.withAlpha (theme::alpha::wash));
                g.fillRoundedRectangle (row.reduced (2).toFloat(), radius::md);
            }
            // round 190xm: the pin's colour as a mark at the row's left (#430), its shortcut at the right (#425), its page (#458)
            const auto& pin = layout.pins[(std::size_t) i];
            if (pin.colour != 0)
            {
                g.setColour (juce::Colour (pin.colour));
                g.fillRoundedRectangle (row.reduced (3, 5).withWidth (4).toFloat(), 1.5f);
            }
            // round 190zc-W (C-customize e8394c, UX-customize-D02): the right column says where the action is in the user's
            // language (it showed the internal id, "menu:File > Export > ..." or "pattern.next"), and a pin whose action
            // isn't there now is greyed with that reason, as its chip is
            const auto place = host.pinPlace != nullptr ? pinPlaceOf (pin.id) : juce::String();
            const auto dead = host.pinPlace != nullptr && place.isEmpty();
            g.setColour (dead ? colour::textDisabled : colour::textPrimary);
            g.drawText (lynx::utf8text::toJuce (pin.name), row.reduced (10, 0).withTrimmedRight (row.getWidth() / 2),
                        juce::Justification::centredLeft, true);
            g.setColour (dead ? colour::warning : colour::textSecondary);
            g.setFont (font (type::small));
            auto id = dead ? tr ("not available now") : place;
            if (host.pinPlace == nullptr)
            {
                id = lynx::utf8text::toJuce (pin.id);
                if (id.startsWith ("menu:"))
                    id = id.substring (5);
            }
            if (layout.pinPageCount() > 1)
                id = tr ("Page {0}", { juce::String (juce::jlimit (0, layout.pinPageCount() - 1, pin.page) + 1) }) + " · " + id;
            auto idArea = row.reduced (10, 0).withTrimmedLeft (row.getWidth() / 2);
            if (const auto keys = pinKeysOf (pin.id); keys.isNotEmpty())
            {
                const auto w = juce::jmin (idArea.getWidth() / 2, juce::roundToInt (textcache::stringWidth (font (type::small), keys)) + 4);
                g.drawText (keys, idArea.removeFromRight (w), juce::Justification::centredRight, true);
                idArea.removeFromRight (8);
            }
            g.drawText (id, idArea, juce::Justification::centredLeft, true);
            g.setFont (font (type::body));
        }
    }
    else if (tab == 2)
    {
        g.drawFittedText (tr ("What the linked Playlist track headers show (Playlist tracks linked to mixer tracks: Settings › LYNX extras). FL's own track headers keep FL's look."),
                          page.withHeight (36), juce::Justification::topLeft, 2, 1.0f);
    }
}

void CustomizePanel::mouseMove (const juce::MouseEvent& e)
{
    // round 190xt (audit C-customize): the hovered row of the Panels list (tab 0) or the Pinned actions list (tab 1)
    auto row = -1;
    if (tab == 0)
    {
        auto list = listArea();
        list.removeFromTop (rowHeight);
        if (list.contains (e.getPosition()))
            if (const auto r = (e.y - list.getY()) / rowHeight; r >= 0 && r < (int) layout.entries.size())
                row = r;
    }
    else if (tab == 1 && pinListArea().contains (e.getPosition()))
        if (const auto r = (e.y - pinListArea().getY()) / rowHeight; juce::isPositiveAndBelow (r, (int) layout.pins.size()))
            row = r;
    if (row != hoverRow)
    {
        hoverRow = row;
        repaint (tab == 0 ? listArea() : pinListArea());
    }
}

void CustomizePanel::mouseExit (const juce::MouseEvent&)
{
    if (hoverRow >= 0)
    {
        hoverRow = -1;
        repaint (tab == 0 ? listArea() : pinListArea());
    }
}

void CustomizePanel::mouseDown (const juce::MouseEvent& e)
{
    if (tab == 0)
    {
        auto list = listArea();
        list.removeFromTop (rowHeight);
        if (list.contains (e.getPosition()))
        {
            const auto row = (e.y - list.getY()) / rowHeight;
            if (row >= 0 && row < (int) layout.entries.size())
                select (layout.entries[(std::size_t) row].group);
        }
    }
    else if (tab == 1 && pinListArea().contains (e.getPosition()))
    {
        const auto row = pinScroll + (e.y - pinListArea().getY()) / rowHeight; // (issue #460: scrolled)
        if (juce::isPositiveAndBelow (row, (int) layout.pins.size()))
            selectPin (row);
    }
}

void CustomizePanel::dragTo (int row)
{
    const auto at = layout.indexOf (selected);
    row = juce::jlimit (0, juce::jmax (0, (int) layout.entries.size() - 1), row);
    if (at < 0 || row == at || ! layout.move (selected, row - at))
        return;
    dragMoved = true;
    rebuild();
    select (selected);
}

void CustomizePanel::mouseDrag (const juce::MouseEvent& e)
{
    if (tab != 0 || e.mouseWasClicked())
        return;
    auto list = listArea();
    list.removeFromTop (rowHeight);
    if (! list.withTrimmedTop (-rowHeight * 2).withTrimmedBottom (-rowHeight * 2).contains (e.getMouseDownPosition()))
        return;
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    dragTo ((e.y - list.getY()) / rowHeight);
}

void CustomizePanel::mouseUp (const juce::MouseEvent&)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);
    if (std::exchange (dragMoved, false))
        changed();
}

bool CustomizePanel::dragRowForCheck (int fromRow, int toRow)
{
    if (! juce::isPositiveAndBelow (fromRow, (int) layout.entries.size()))
        return false;
    select (layout.entries[(std::size_t) fromRow].group);
    dragTo (toRow);
    const auto moved = std::exchange (dragMoved, false);
    if (moved)
        changed();
    return moved;
}

void CustomizePanel::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    // issue #460 (round 190wc): the wheel scrolls the Pinned actions list (three rows a notch; a trackpad by its distance)
    if (tab == 1 && pinListArea().contains (e.getPosition()) && (int) layout.pins.size() > pinRowsShown())
    {
        const auto delta = std::abs (wheel.deltaY) >= std::abs (wheel.deltaX) ? wheel.deltaY : wheel.deltaX;
        const auto rows = wheel.isSmooth ? -juce::roundToInt (delta * 8.0f) : (delta < 0.0f ? 3 : delta > 0.0f ? -3 : 0);
        scrollPinsTo (pinScroll + (wheel.isReversed ? -rows : rows));
        return;
    }
    juce::Component::mouseWheelMove (e, wheel);
}

bool CustomizePanel::keyPressed (const juce::KeyPress& key)
{
    const auto up = key.getKeyCode() == juce::KeyPress::upKey, down = key.getKeyCode() == juce::KeyPress::downKey;
    if (tab == 1 && (up || down) && ! layout.pins.empty()) // (issue #460: the arrows walk the pins, the list follows)
    {
        if (key.getModifiers().isAltDown())
            (up ? pinUpButton : pinDownButton).triggerClick();
        else
            selectPin (selectedPin + (up ? -1 : 1));
        return true;
    }
    if (tab != 0 || (! up && ! down))
        return false;

    if (key.getModifiers().isAltDown())
        move (up ? -1 : 1);
    else
    {
        const auto at = juce::jlimit (0, (int) layout.entries.size() - 1, layout.indexOf (selected) + (up ? -1 : 1));
        select (layout.entries[(std::size_t) at].group);
    }
    return true;
}

// --- edit mode ---------------------------------------------------------------------------------------

Icon EditOverlay::groupIcon (toolbarlayout::Group g)
{
    using toolbarlayout::Group;
    switch (g)
    {
        case Group::transport: return Icon::play;
        case Group::master: return Icon::tuningFork;
        case Group::record: return Icon::metronome;
        case Group::snap: return Icon::magnet;
        case Group::windows: return Icon::playlist;
        case Group::file: return Icon::save;
        case Group::meters: return Icon::settings;
        case Group::output: return Icon::listen;
        case Group::chord: return Icon::pianoRoll;
        case Group::multilink: return Icon::link;
        case Group::key: return Icon::scaleSnap;
        case Group::pinned: return Icon::pin;     // (round 190ss)
        case Group::worktime: return Icon::clock; // (round 190ss)
        case Group::count_: break;
    }
    return Icon::none;
}

EditOverlay::EditOverlay (Host h, int height) : host (std::move (h)), toolbarHeight (height)
{
    setWantsKeyboardFocus (true);
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);

    presetBox.setTextWhenNothingSelected (tr ("Custom"));
    fillPresetBox();
    presetBox.onChange = [this] {
        const auto id = presetBox.getSelectedId();
        if (id >= userPresetId) // round 190ss: the user's own presets too (FL's tray lists its User Presets)
        {
            const auto presets = host.userPresets ? host.userPresets() : std::vector<toolbarlayout::UserPreset>();
            if (juce::isPositiveAndBelow (id - userPresetId, (int) presets.size()))
                apply (toolbarlayout::applyUserPreset (host.layout(), presets[(std::size_t) (id - userPresetId)]));
        }
        else if (id > 0)
            apply (toolbarlayout::applyPreset (host.layout(), (toolbarlayout::Preset) (id - 1)));
    };
    ui::setHint (presetBox, tr ("Toolbar presets: which panels show (LYNX SHARE's own layouts)"), false);
    resetButton.setButtonText (tr ("Reset"));
    resetButton.onClick = [this] {
        auto l = toolbarlayout::Layout::makeDefault();
        const auto now = host.layout();
        l.iconSize = now.iconSize;
        l.uiScale = now.uiScale;
        l.keepPinsOf (now); // (round 190ss: the pinned actions are the user's)
        apply (l);
        // round 190wt (audit W3 UX-customize-D01): the reset can be undone from its notice
        ui::notify ({ ui::Notice::Kind::done, tr ("The toolbar is back to its default layout."), {}, tr ("Undo"),
                      [safe = juce::Component::SafePointer<EditOverlay> (this), now] {
                          if (safe != nullptr)
                              safe->apply (now);
                      },
                      10000, "toolbar.reset" });
    };
    ui::setHint (resetButton, tr ("Every panel back, in the default order"));
    doneButton.setButtonText (tr ("Done"));
    doneButton.onClick = [this] {
        if (host.done)
            host.done();
    };
    ui::setHint (doneButton, tr ("Leave the toolbar's edit mode  [Esc]"));

    for (auto* c : std::initializer_list<juce::Component*> { &presetBox, &resetButton, &doneButton })
    {
        c->setMouseCursor (juce::MouseCursor::NormalCursor);
        addAndMakeVisible (c);
    }
    layoutChanged();
}

void EditOverlay::setToolbarHeight (int height)
{
    toolbarHeight = height;
    resized();
    repaint();
}

void EditOverlay::fillPresetBox()
{
    presetBox.clear (juce::dontSendNotification);
    for (int p = 0; p < toolbarlayout::presetCount; ++p)
        presetBox.addItem (tr (toolbarlayout::presetName ((toolbarlayout::Preset) p)), p + 1);
    const auto presets = host.userPresets ? host.userPresets() : std::vector<toolbarlayout::UserPreset>();
    if (! presets.empty())
    {
        presetBox.addSectionHeading (tr ("User presets"));
        for (int i = 0; i < (int) presets.size(); ++i)
            presetBox.addItem (lynx::utf8text::toJuce (presets[(std::size_t) i].name), userPresetId + i);
    }
    const auto layout = host.layout();
    if (const auto mine = toolbarlayout::matchingUserPreset (presets, layout); mine >= 0)
        presetBox.setSelectedId (userPresetId + mine, juce::dontSendNotification);
    else
    {
        const auto p = toolbarlayout::matchingPreset (layout);
        presetBox.setSelectedId (p < toolbarlayout::presetCount ? p + 1 : 0, juce::dontSendNotification);
    }
}

void EditOverlay::layoutChanged()
{
    fillPresetBox();
    repaint();
}

void EditOverlay::resized()
{
    auto row = trayArea().reduced (12, 0).removeFromBottom (40).withSizeKeepingCentre (getWidth() - 24, 28);
    doneButton.setBounds (row.removeFromRight (90));
    row.removeFromRight (8);
    resetButton.setBounds (row.removeFromRight (90));
    row.removeFromRight (8);
    presetBox.setBounds (row.removeFromRight (190));
}

juce::Rectangle<int> EditOverlay::chipArea() const
{
    auto area = trayArea().reduced (12, 0);
    area.removeFromTop (22);
    area.removeFromBottom (6);
    return area.withTrimmedRight (390 + 12).withHeight (juce::jmin (area.getHeight(), 60));
}

juce::Rectangle<int> EditOverlay::chipBounds (int index) const
{
    const auto area = chipArea();
    const auto w = juce::jlimit (60, 132, area.getWidth() / toolbarlayout::groupCount);
    return { area.getX() + index * w, area.getY(), w - 6, area.getHeight() };
}

int EditOverlay::panelAt (juce::Point<int> p) const
{
    if (p.y >= toolbarHeight)
        return -1;
    const auto panels = host.panels();
    for (int g = 0; g < toolbarlayout::groupCount; ++g)
        if (panels[(std::size_t) g].contains (p))
            return g;
    return -1;
}

int EditOverlay::chipAt (juce::Point<int> p) const
{
    for (int g = 0; g < toolbarlayout::groupCount; ++g)
        if (chipBounds (g).contains (p))
            return g;
    return -1;
}

int EditOverlay::dropX() const
{
    if (! dragging || pressedGroup < 0 || dragPos.y >= toolbarHeight || dragPos.y < 0)
        return -1;
    const auto panels = host.panels();
    const auto layout = host.layout();
    std::vector<std::pair<toolbarlayout::Group, int>> shown;
    int lastRight = -1;
    for (const auto& e : layout.entries)
        if (const auto& r = panels[(std::size_t) e.group]; ! r.isEmpty())
        {
            shown.push_back ({ e.group, r.getCentreX() });
            if (e.group != (toolbarlayout::Group) pressedGroup)
                lastRight = juce::jmax (lastRight, r.getRight());
        }
    const auto before = toolbarlayout::dropBefore (shown, (toolbarlayout::Group) pressedGroup, dragPos.x);
    if (before >= toolbarlayout::groupCount)
        return lastRight >= 0 ? lastRight + 4 : host.fixedArea().getRight() + 8;
    return panels[(std::size_t) before].getX() - 5;
}

int EditOverlay::gripX (int target) const
{
    if (target == toolbarlayout::groupCount)
    {
        const auto fixed = host.fixedArea();
        return fixed.isEmpty() || host.hintWidth == nullptr ? -1 : fixed.getRight() - 4;
    }
    if (! juce::isPositiveAndBelow (target, toolbarlayout::groupCount) || ! toolbarlayout::resizable ((toolbarlayout::Group) target))
        return -1;
    const auto r = host.panels()[(std::size_t) target];
    return r.isEmpty() ? -1 : r.getRight() - 5;
}

int EditOverlay::gripAt (juce::Point<int> p) const
{
    if (p.y < 0 || p.y >= toolbarHeight)
        return -1;
    for (int t = 0; t <= toolbarlayout::groupCount; ++t)
        if (const auto x = gripX (t); x >= 0 && std::abs (p.x - x) <= 4)
            return t;
    return -1;
}

void EditOverlay::apply (toolbarlayout::Layout layout)
{
    if (host.setLayout)
        host.setLayout (layout);
    layoutChanged();
}

void EditOverlay::move (toolbarlayout::Group g, int delta)
{
    // among the panels on the toolbar: before the previous one, or before the one after the next
    auto layout = host.layout();
    std::vector<toolbarlayout::Group> shown;
    for (const auto& e : layout.entries)
        if (e.shown)
            shown.push_back (e.group);
    const auto at = (int) (std::find (shown.begin(), shown.end(), g) - shown.begin());
    if (at >= (int) shown.size())
        return;
    if (delta < 0 && at > 0)
        layout.placeBefore (g, &shown[(std::size_t) at - 1]);
    else if (delta > 0 && at + 1 < (int) shown.size())
    {
        if (at + 2 < (int) shown.size())
            layout.placeBefore (g, &shown[(std::size_t) at + 2]);
        else
            layout.placeBefore (g, nullptr);
    }
    apply (layout);
}

void EditOverlay::showPanelMenu (toolbarlayout::Group g, bool inTray)
{
    const auto layout = host.layout();
    const auto shown = layout.isShown (g);
    juce::PopupMenu menu;
    menu.addSectionHeader (tr (toolbarlayout::groupName (g)));
    if (shown)
    {
        menu.addItem (tr ("Remove from the toolbar"), [this, g] {
            auto l = host.layout();
            l.setShown (g, false);
            apply (l);
        });
        menu.addItem (tr ("Move left"), ! inTray, false, [this, g] { move (g, -1); });
        menu.addItem (tr ("Move right"), ! inTray, false, [this, g] { move (g, 1); });
    }
    else
        menu.addItem (tr ("Add to the toolbar"), [this, g] {
            auto l = host.layout();
            l.setShown (g, true);
            apply (l);
        });
    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}

void EditOverlay::paint (juce::Graphics& g)
{
    using namespace theme;
    const auto layout = host.layout();
    const auto panels = host.panels();

    // the toolbar: a wash over it, each panel outlined with its name
    g.setColour (colour::bg0.withAlpha (0.45f));
    g.fillRect (0, 0, getWidth(), toolbarHeight);

    if (const auto fixed = host.fixedArea(); ! fixed.isEmpty())
    {
        g.setColour (colour::bg0.withAlpha (0.35f));
        g.fillRoundedRectangle (fixed.toFloat().reduced (1.0f), radius::md);
    }

    for (int i = 0; i < toolbarlayout::groupCount; ++i)
    {
        const auto r = panels[(std::size_t) i].toFloat().reduced (1.5f, 3.0f);
        if (r.isEmpty())
            continue;
        const auto isDragged = dragging && ! pressedInTray && pressedGroup == i;
        const auto hot = hoverPanel == i && ! dragging;
        g.setColour (isDragged ? colour::accent.withAlpha (theme::alpha::faint) : colour::bg4.withAlpha (hot ? 0.35f : 0.15f));
        g.fillRoundedRectangle (r, radius::md);
        g.setColour (isDragged || hot ? colour::accent : colour::borderStrong);
        g.drawRoundedRectangle (r, radius::md, isDragged ? 1.5f : 1.0f);

        // the name, on a small tab at the top left
        const auto name = tr (toolbarlayout::groupName ((toolbarlayout::Group) i));
        const juce::Font f (font (type::caption - 1.0f, true));
        const auto w = juce::jmin ((int) r.getWidth() - 6, juce::GlyphArrangement::getStringWidthInt (f, name) + 10);
        const auto tab = juce::Rectangle<float> (r.getX() + 3.0f, r.getY() + 2.0f, (float) w, 13.0f);
        g.setColour (hot || isDragged ? colour::accent : colour::bg6);
        g.fillRoundedRectangle (tab, 3.0f);
        g.setColour (colour::onAccent);
        g.setFont (f);
        g.drawText (name, tab, juce::Justification::centred, true);
    }

    // round 190ss: the grips of the panels that can be made wider or narrower (FL: a resize cursor on their right edge)
    for (int t = 0; t <= toolbarlayout::groupCount; ++t)
        if (const auto x = gripX (t); x >= 0)
        {
            const auto hot = hoverGrip == t || resizeTarget == t;
            const auto bar = juce::Rectangle<float> ((float) x - 1.5f, (float) toolbarHeight * 0.3f, 3.0f, (float) toolbarHeight * 0.4f);
            g.setColour (hot ? colour::accent : colour::textSecondary.withAlpha (0.7f));
            g.fillRoundedRectangle (hot ? bar.expanded (1.0f, 2.0f) : bar, 1.5f);
        }

    // where a dragged panel lands
    if (const auto x = dropX(); x >= 0)
    {
        g.setColour (colour::accent);
        g.fillRoundedRectangle ((float) x - 1.5f, 4.0f, 3.0f, (float) toolbarHeight - 8.0f, 1.5f);
    }

    // the tray
    const auto tray = trayArea();
    const auto overTray = dragging && ! pressedInTray && tray.contains (dragPos);
    g.setColour (colour::bg2);
    g.fillRect (tray);
    g.setColour (overTray ? colour::accent : colour::border);
    g.fillRect (tray.withHeight (overTray ? 2 : 1));

    g.setFont (font (type::small, true));
    g.setColour (overTray ? colour::accentHover : colour::textSecondary);
    g.drawText (overTray ? tr ("Release to remove this panel from the toolbar")
                         : tr ("Edit toolbar: drag panels to move them, drag a panel here to remove it, drag one from here onto the toolbar to add it"),
                tray.reduced (12, 0).withHeight (22), juce::Justification::centredLeft, true);

    for (int i = 0; i < toolbarlayout::groupCount; ++i)
    {
        const auto group = (toolbarlayout::Group) i;
        const auto shown = layout.isShown (group);
        const auto r = chipBounds (i).toFloat();
        const auto hot = hoverChip == i && ! dragging;
        g.setColour (shown ? colour::bg3 : colour::bg4);
        g.fillRoundedRectangle (r, radius::md);
        g.setColour (hot ? colour::accent : shown ? colour::border : colour::borderStrong);
        g.drawRoundedRectangle (r.reduced (0.5f), radius::md, 1.0f);

        auto inner = r.reduced (6.0f, 5.0f);
        const auto iconColour = shown ? colour::textDisabled : colour::textPrimary;
        icons::draw (g, groupIcon (group), inner.removeFromTop (18.0f).withSizeKeepingCentre (18.0f, 18.0f), iconColour);
        g.setFont (font (type::caption - 1.0f));
        g.setColour (shown ? colour::textDisabled : colour::textPrimary);
        g.drawFittedText (tr (toolbarlayout::groupName (group)), inner.toNearestInt(), juce::Justification::centred, 2, 1.0f);
        if (shown) // a tick: it is on the toolbar
        {
            g.setColour (colour::ledOn.withAlpha (0.8f));
            icons::draw (g, Icon::check, { r.getRight() - 15.0f, r.getY() + 3.0f, 12.0f, 12.0f }, colour::ledOn.withAlpha (0.8f));
        }
    }

    // the dragged panel follows the mouse
    if (dragging && dragImage.isValid())
    {
        g.setOpacity (0.85f);
        g.drawImageAt (dragImage, dragPos.x - grabOffset.x, dragPos.y - grabOffset.y);
    }
}

void EditOverlay::mouseMove (const juce::MouseEvent& e)
{
    const auto grip = gripAt (e.getPosition());
    const auto p = grip >= 0 ? -1 : panelAt (e.getPosition()), c = chipAt (e.getPosition());
    setMouseCursor (grip >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    if (p != hoverPanel || c != hoverChip || grip != hoverGrip)
    {
        hoverPanel = p;
        hoverChip = c;
        hoverGrip = grip;
        repaint();
    }
}

void EditOverlay::mouseExit (const juce::MouseEvent&)
{
    hoverPanel = hoverChip = -1;
    repaint();
}

void EditOverlay::mouseDown (const juce::MouseEvent& e)
{
    // round 190ss: a press on a grip resizes its panel
    if (const auto grip = gripAt (e.getPosition()); grip >= 0 && e.mods.isLeftButtonDown())
    {
        resizeTarget = grip;
        resizeStart = grip == toolbarlayout::groupCount ? host.hintWidth() : host.panels()[(std::size_t) grip].getWidth() - 10;
        pressedGroup = -1;
        dragging = false;
        return;
    }
    dragging = false;
    pressedGroup = panelAt (e.getPosition());
    pressedInTray = false;
    if (pressedGroup < 0)
    {
        pressedGroup = chipAt (e.getPosition());
        pressedInTray = pressedGroup >= 0;
    }

    if (pressedGroup >= 0 && e.mods.isPopupMenu())
    {
        showPanelMenu ((toolbarlayout::Group) pressedGroup, pressedInTray);
        pressedGroup = -1;
    }
}

void EditOverlay::mouseDrag (const juce::MouseEvent& e)
{
    if (resizeTarget >= 0) // (round 190ss) live, as FL's edit mode
    {
        auto layout = host.layout();
        const auto w = juce::jlimit (40, toolbarlayout::maxPanelWidth, resizeStart + e.getDistanceFromDragStartX());
        if (resizeTarget == toolbarlayout::groupCount)
            layout.hintWidth = w;
        else
            layout.setWidth ((toolbarlayout::Group) resizeTarget, w);
        apply (layout);
        ui::postHint ({ tr ("Panel width"), juce::String (w) + " px", false, false }, 1500);
        repaint();
        return;
    }
    if (pressedGroup < 0 || ! e.mods.isLeftButtonDown())
        return;

    if (! dragging && e.getDistanceFromDragStart() > 4)
    {
        dragging = true;
        const auto from = pressedInTray ? chipBounds (pressedGroup) : host.panels()[(std::size_t) pressedGroup];
        grabOffset = e.getMouseDownPosition() - from.getPosition();
        dragImage = ! pressedInTray && host.snapshot ? host.snapshot (from) : juce::Image();
        if (! dragImage.isValid()) // a chip: its own picture
        {
            dragImage = juce::Image (juce::Image::ARGB, from.getWidth(), from.getHeight(), true);
            juce::Graphics ig (dragImage);
            ig.setColour (theme::colour::bg4);
            ig.fillRoundedRectangle (dragImage.getBounds().toFloat(), theme::radius::md);
            ig.setColour (theme::colour::accent);
            ig.drawRoundedRectangle (dragImage.getBounds().toFloat().reduced (0.5f), theme::radius::md, 1.0f);
            icons::draw (ig, groupIcon ((toolbarlayout::Group) pressedGroup), { 6.0f, 5.0f, 18.0f, 18.0f }, theme::colour::textPrimary);
            ig.setFont (theme::font (theme::type::caption));
            ig.setColour (theme::colour::textPrimary);
            ig.drawFittedText (tr (toolbarlayout::groupName ((toolbarlayout::Group) pressedGroup)), dragImage.getBounds().reduced (6).withTrimmedTop (18),
                               juce::Justification::centred, 2);
        }
    }

    if (dragging)
    {
        dragPos = e.getPosition();
        repaint();
    }
}

void EditOverlay::mouseUp (const juce::MouseEvent& e)
{
    if (resizeTarget >= 0)
    {
        resizeTarget = -1;
        repaint();
        return;
    }
    if (! dragging || pressedGroup < 0)
    {
        pressedGroup = -1;
        dragging = false;
        return;
    }

    const auto group = (toolbarlayout::Group) pressedGroup;
    const auto at = e.getPosition();
    auto layout = host.layout();

    if (at.y >= 0 && at.y < toolbarHeight) // onto the toolbar: shown, before the panel right of the drop point
    {
        const auto panels = host.panels();
        std::vector<std::pair<toolbarlayout::Group, int>> shown;
        for (const auto& entry : layout.entries)
            if (! panels[(std::size_t) entry.group].isEmpty())
                shown.push_back ({ entry.group, panels[(std::size_t) entry.group].getCentreX() });
        const auto before = toolbarlayout::dropBefore (shown, group, at.x);
        layout.setShown (group, true);
        if (before >= toolbarlayout::groupCount)
            layout.placeBefore (group, nullptr);
        else
        {
            const auto target = (toolbarlayout::Group) before;
            layout.placeBefore (group, &target);
        }
    }
    else if (! pressedInTray && trayArea().contains (at)) // into the tray: removed
        layout.setShown (group, false);

    dragging = false;
    pressedGroup = -1;
    dragImage = {};
    apply (layout);
    repaint();
}

void EditOverlay::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const auto grip = gripAt (e.getPosition()); grip >= 0) // round 190ss: the panel's own width again (Auto)
    {
        auto layout = host.layout();
        if (grip == toolbarlayout::groupCount)
            layout.hintWidth = 0;
        else
            layout.setWidth ((toolbarlayout::Group) grip, 0);
        resizeTarget = -1;
        apply (layout);
        return;
    }
    if (const auto c = chipAt (e.getPosition()); c >= 0)
    {
        auto layout = host.layout();
        layout.setShown ((toolbarlayout::Group) c, ! layout.isShown ((toolbarlayout::Group) c));
        apply (layout);
    }
}

bool EditOverlay::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey || key == juce::KeyPress::returnKey)
    {
        if (host.done)
            host.done();
        return true;
    }
    return false;
}

ui::Hint EditOverlay::hintAt (juce::Point<int> p)
{
    ui::Hint h;
    h.hasMenu = true;
    if (const auto grip = gripAt (p); grip >= 0) // round 190ss
    {
        const auto layout = host.layout();
        const auto set = grip == toolbarlayout::groupCount ? layout.hintWidth : layout.widthOf ((toolbarlayout::Group) grip);
        h.text = (grip == toolbarlayout::groupCount ? tr ("Hint bar") : tr (toolbarlayout::groupName ((toolbarlayout::Group) grip))) + ": "
                 + tr ("[LMB] drag to set its width  [2xLMB] its own width (Auto)");
        h.value = set > 0 ? juce::String (set) + " px" : tr ("Auto");
        h.hasMenu = false;
        return h;
    }
    if (const auto panel = panelAt (p); panel >= 0)
    {
        h.text = tr (toolbarlayout::groupName ((toolbarlayout::Group) panel)) + ": "
                 + tr ("[LMB] drag to move it  drag it into the tray to remove it  [RMB] menu");
        return h;
    }
    if (const auto chip = chipAt (p); chip >= 0)
    {
        const auto shown = host.layout().isShown ((toolbarlayout::Group) chip);
        h.text = tr (toolbarlayout::groupName ((toolbarlayout::Group) chip)) + ": "
                 + (shown ? tr ("on the toolbar  [2xLMB] remove it  [RMB] menu") : tr ("drag it onto the toolbar to add it there  [2xLMB] add it at the end  [RMB] menu"));
        return h;
    }
    if (p.y < toolbarHeight)
        h.text = tr ("Edit toolbar: the menu and the hint bar stay first  [Esc] done");
    else
        h.text = tr ("Edit toolbar: drag panels to and from the toolbar  [Esc] done");
    h.hasMenu = false;
    return h;
}

// --- round 190iv: SignatureBox, QuantBox, SaveStatus ------------------------------------------------------------------

void SignatureBox::setLook (toolbarlayout::Look l)
{
    if (l != look)
    {
        look = l;
        repaint();
    }
}

juce::String SignatureBox::text() const
{
    const auto& song = engine.getSong();
    if (look == toolbarlayout::Look::simple) // round 190ol (P6): the signature at the song's start (a change at bar 1 included)
        return juce::String (signatureedit::text (signatureedit::atStart (song)));
    return juce::String (song.beatsPerBar) + " / " + juce::String (song.beatUnit);
}

void SignatureBox::update()
{
    // (the timer's check compares two numbers; the text is made only when they changed)
    const auto& song = engine.getSong();
    const auto start = look == toolbarlayout::Look::simple ? signatureedit::atStart (song) : std::pair { song.beatsPerBar, song.beatUnit };
    if (const auto now = start.first * 1000 + start.second; now != shownSignature)
    {
        shownSignature = now;
        shown = text();
        repaint();
    }
}

void SignatureBox::paint (juce::Graphics& g)
{
    const auto t = shown.isEmpty() ? text() : shown;
    if (look == toolbarlayout::Look::live)
    {
        paintLiveBox (g, getLocalBounds(), isMouseOver());
        paintLiveText (g, t, getLocalBounds());
        return;
    }
    paintCapsuleHover (g, getLocalBounds(), isMouseOver() && isEnabled(), true); // (the tempo capsule's last segment)
    // (round 190zp-a: the size follows Text size, and a larger one steps down to the capsule's width; 15 px at 100 %)
    g.setFont (theme::fitToWidth (theme::font (theme::px (15.0f), true), t, (float) getWidth() - 6.0f, 11.0f));
    g.setColour (isEnabled() ? theme::colour::textPrimary : theme::colour::textDisabled); // (round 190jj: greyed while recording)
    g.drawText (t, getLocalBounds(), juce::Justification::centred, false);
}

juce::PopupMenu SignatureBox::makeMenu()
{
    juce::PopupMenu menu;
    const auto& song = engine.getSong();
    if (look == toolbarlayout::Look::simple)
        return simpleMenu (true); // (the numerator's list; mouseDown picks the half that was clicked)
    // (the Pattern menu's "Song time signature" list)
    for (int beats : { 2, 3, 4, 5, 6, 7, 8, 9, 12 })
        menu.addItem (juce::String (beats) + "/4", true, song.beatsPerBar == beats && song.beatUnit == 4, [this, beats] {
            engine.editSong ([beats] (Song& s) {
                s.beatsPerBar = beats;
                s.beatUnit = 4;
            });
            update();
        });
    return menu;
}

// Round 190ol (P6, BandLab live check s/ANSWERS.md): BandLab's "4 / 4" is two controls — a click on the top number opens a
// list of numerators (1-6), one on the bottom number a list of denominators (1, 2, 4, 8); the "/" does nothing. They set
// the signature at the song's start (core/SignatureEdit.h: a change at bar 1 is updated instead). LYNX's own values follow
// after a separator: numerators 7-16 and the denominator 16. Changes from a bar on are on the ruler's right-click.
juce::PopupMenu SignatureBox::simpleMenu (bool numerator)
{
    juce::PopupMenu menu;
    const auto now = signatureedit::atStart (engine.getSong());
    const auto set = [this, numerator] (int value) {
        engine.editSong ([numerator, value] (Song& s) {
            const auto sig = signatureedit::atStart (s);
            signatureedit::set (s, 0, numerator ? value : sig.first, numerator ? sig.second : value);
        });
        update();
    };
    if (numerator)
    {
        for (int n = 1; n <= signatureedit::maxNumerator; ++n)
        {
            if (n == signatureedit::bandlabMaxNumerator + 1)
                menu.addSeparator();
            menu.addItem (juce::String (n), true, now.first == n, [set, n] { set (n); });
        }
    }
    else
    {
        for (const auto d : signatureedit::bandlabDenominators)
            menu.addItem (juce::String (d), true, now.second == d, [set, d] { set (d); });
        menu.addSeparator();
        menu.addItem ("16", true, now.second == 16, [set] { set (16); });
    }
    return menu;
}

void SignatureBox::mouseDown (const juce::MouseEvent& e)
{
    if (look == toolbarlayout::Look::simple)
    {
        // the half under the pointer: the numerator left of the "/", the denominator right of it (a narrow middle: nothing)
        const auto centre = getWidth() / 2;
        if (std::abs (e.x - centre) <= 3)
            return;
        simpleMenu (e.x < centre).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
        return;
    }
    if (e.mods.isLeftButtonDown() || e.mods.isPopupMenu())
        makeMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
}

ui::Hint SignatureBox::hintAt (juce::Point<int>)
{
    if (look == toolbarlayout::Look::simple) // (round 190ol, P6)
        return { tr ("Song time signature at the start; right-click the timeline's ruler to change it from a bar on"), {}, false, true };
    return { tr ("Song time signature"), {}, false, true };
}

namespace
{
// the launch quantisations, as the clip grid's footer box lists them (ClipGridComponent.cpp quantNames, Global left out)
const std::pair<LaunchQuant, const char*> globalQuantNames[] = {
    { LaunchQuant::none, TR_NOOP ("None") }, { LaunchQuant::bars8, TR_NOOP ("8 bars") }, { LaunchQuant::bars4, TR_NOOP ("4 bars") },
    { LaunchQuant::bars2, TR_NOOP ("2 bars") }, { LaunchQuant::bar, TR_NOOP ("1 bar") }, { LaunchQuant::half, "1/2" },
    { LaunchQuant::halfTriplet, "1/2T" }, { LaunchQuant::quarter, "1/4" }, { LaunchQuant::quarterTriplet, "1/4T" },
    { LaunchQuant::eighth, "1/8" }, { LaunchQuant::eighthTriplet, "1/8T" }, { LaunchQuant::sixteenth, "1/16" },
    { LaunchQuant::sixteenthTriplet, "1/16T" }, { LaunchQuant::thirtySecond, "1/32" }
};
juce::String quantName (LaunchQuant q)
{
    for (const auto& [value, name] : globalQuantNames)
        if (value == q)
            return value == LaunchQuant::none || value <= LaunchQuant::bar ? tr (name) : juce::String (name);
    return {};
}
LaunchQuant globalQuantOf (const Song& song)
{
    return song.clipGrid ? song.clipGrid->globalQuant : ClipGrid {}.globalQuant;
}
} // namespace

juce::String QuantBox::text() const { return quantName (globalQuantOf (engine.getSong())); }

void QuantBox::update()
{
    if (const auto now = (int) globalQuantOf (engine.getSong()); now != shownQuant)
    {
        shownQuant = now;
        shown = text();
        repaint();
    }
}

void QuantBox::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds();
    paintLiveBox (g, area, isMouseOver());
    paintLiveText (g, shown.isEmpty() ? text() : shown, area.withTrimmedRight (9), false, juce::Justification::centredLeft);
    paintLiveArrow (g, area, live::text);
}

juce::PopupMenu QuantBox::makeMenu()
{
    juce::PopupMenu menu;
    const auto now = globalQuantOf (engine.getSong());
    for (const auto& [q, name] : globalQuantNames)
        menu.addItem (quantName (q), true, q == now, [this, q = q] {
            engine.editSong ([q] (Song& s) { launcher::ensureGrid (s).globalQuant = q; }, false);
            update();
        });
    return menu;
}

void QuantBox::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isLeftButtonDown() || e.mods.isPopupMenu())
        makeMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
}

ui::Hint QuantBox::hintAt (juce::Point<int>)
{
    return { tr ("Launch quantization: when a launched clip starts"), {}, false, true };
}

void SaveStatus::set (toolbarlayout::SaveState newState, const juce::String& newText)
{
    if (known && newState == state && newText == text)
        return;
    known = true;
    state = newState;
    text = newText;
    repaint();
}

void SaveStatus::paint (juce::Graphics& g)
{
    using namespace theme;
    using toolbarlayout::SaveState;
    const auto pill = getLocalBounds().toFloat().withSizeKeepingCentre ((float) getWidth(), (float) toolbarlayout::simplebar::statusHeight);
    if (isMouseOver())
    {
        g.setColour (colour::bg4);
        g.fillRoundedRectangle (pill, pill.getHeight() / 2.0f);
    }
    // issue #442 (round 190xm): no icon (the cloud read as an upload that never happens, and a disk would sit beside the
    // Save button's): the words say it, in the warning colour while there are unsaved changes
    const auto content = pill.reduced (10.0f, 0.0f);
    g.setFont (font (type::small));
    g.setColour (state == SaveState::fresh ? colour::textSecondary : state == SaveState::unsaved ? colour::warning : colour::textPrimary);
    g.drawFittedText (text, content.toNearestInt(), juce::Justification::centredLeft, 1, 1.0f);
}

void SaveStatus::mouseUp (const juce::MouseEvent& e)
{
    if (getLocalBounds().contains (e.getPosition()) && ! e.mods.isPopupMenu() && onSave)
        onSave();
}

ui::Hint SaveStatus::hintAt (juce::Point<int>)
{
    return { trKeys ("LYNX backs your work up by itself. Click to save the project ({0})", { ui::keytext::action ("file.save") }), {}, false, false };
}
} // namespace lynx::toolbar

// The process memory comes from the OS; its headers go last (windows.h defines macros such as `small`).
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #define PSAPI_VERSION 2 // GetProcessMemoryInfo from kernel32 (K32GetProcessMemoryInfo): no extra library
 #include <windows.h>
 #include <psapi.h>
 #include <tlhelp32.h>
#elif JUCE_LINUX
 #include <unistd.h> // getpid (round 190yf)
#endif

std::int64_t lynx::toolbar::PerformanceMeter::processPrivateBytes()
{
#if JUCE_WINDOWS
    PROCESS_MEMORY_COUNTERS_EX counters {};
    if (GetProcessMemoryInfo (GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*) &counters, sizeof (counters)))
        return (std::int64_t) counters.PrivateUsage;
    return 0;
#else
    return processMemoryBytes();
#endif
}

int lynx::toolbar::PerformanceMeter::threadCount()
{
#if JUCE_WINDOWS
    const auto snap = CreateToolhelp32Snapshot (TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE)
        return 0;
    THREADENTRY32 entry {};
    entry.dwSize = sizeof (entry);
    int n = 0;
    const auto self = GetCurrentProcessId();
    for (auto ok = Thread32First (snap, &entry); ok; ok = Thread32Next (snap, &entry))
        if (entry.th32OwnerProcessID == self)
            ++n;
    CloseHandle (snap);
    return n;
#elif JUCE_LINUX
    for (const auto& line : juce::StringArray::fromLines (juce::File ("/proc/self/status").loadFileAsString()))
        if (line.startsWith ("Threads:"))
            return line.fromFirstOccurrenceOf (":", false, false).trim().getIntValue();
    return 0;
#else
    return 0;
#endif
}

std::pair<int, int> lynx::toolbar::PerformanceMeter::guiHandles()
{
#if JUCE_WINDOWS
    return { (int) GetGuiResources (GetCurrentProcess(), 0 /* GR_GDIOBJECTS */), (int) GetGuiResources (GetCurrentProcess(), 1 /* GR_USEROBJECTS */) };
#else
    return { -1, -1 };
#endif
}

std::int64_t lynx::toolbar::PerformanceMeter::processMemoryBytes()
{
#if JUCE_WINDOWS
    PROCESS_MEMORY_COUNTERS counters {};
    if (GetProcessMemoryInfo (GetCurrentProcess(), &counters, sizeof (counters)))
        return (std::int64_t) counters.WorkingSetSize;
    return 0;
#elif JUCE_LINUX
    // resident pages, from /proc
    const auto fields = juce::StringArray::fromTokens (juce::File ("/proc/self/statm").loadFileAsString(), " ", "");
    return fields.size() > 1 ? (std::int64_t) fields[1].getLargeIntValue() * 4096 : 0;
#else
    return 0;
#endif
}

namespace
{
int treeChildren = 0; // (round 190zo-C: how many helper processes the last listing found)
int treeListings = 0; // (round 191p: the process-tree listings so far; the self-test counts them)
}

namespace juce { extern std::atomic<juce::uint32> lynxChildProcessStarts; } // (JUCE fix 510, round 191p: programs started)

int lynx::toolbar::PerformanceMeter::processTreeListings()
{
    return treeListings;
}

int lynx::toolbar::PerformanceMeter::childProcessCount()
{
    return treeChildren;
}

// round 190yf (M-memory): the process tree's working set. The descendants (bridged plugin hosts and other helpers this
// process started, and theirs) are listed; their working sets are read on every call.
// Round 191p: listed again only when the tree can have changed (core/TreeListing.h): after this process started a
// program, every 30 s, and afresh for the breakdown (`fresh`), not every 2 s (on Windows each listing cost ~23 M cycles,
// the empty project's idle regression vs 0.1.34). A helper that ended is dropped at the read that finds it gone.
std::int64_t lynx::toolbar::PerformanceMeter::processTreeMemoryBytes (bool fresh)
{
    auto total = processMemoryBytes();
#if JUCE_WINDOWS || JUCE_LINUX
    static std::vector<std::int64_t> children;
    static juce::uint32 listedAt = 0, startsThen = 0;
    static bool listed = false;
    const auto now = juce::Time::getMillisecondCounter();
    const auto starts = juce::lynxChildProcessStarts.load (std::memory_order_relaxed);
    if (treelisting::due (listed, fresh, starts, startsThen, now - listedAt))
    {
        listed = true;
        listedAt = now;
        startsThen = starts;
        ++treeListings;
        children.clear();
        std::vector<std::pair<std::int64_t, std::int64_t>> parentOf; // (pid, parent pid)
   #if JUCE_WINDOWS
        const auto snap = CreateToolhelp32Snapshot (TH32CS_SNAPPROCESS, 0);
        if (snap != INVALID_HANDLE_VALUE)
        {
            PROCESSENTRY32W entry {};
            entry.dwSize = sizeof (entry);
            for (auto ok = Process32FirstW (snap, &entry); ok; ok = Process32NextW (snap, &entry))
                parentOf.emplace_back ((std::int64_t) entry.th32ProcessID, (std::int64_t) entry.th32ParentProcessID);
            CloseHandle (snap);
        }
        const auto self = (std::int64_t) GetCurrentProcessId();
   #else
        for (const auto& dir : juce::File ("/proc").findChildFiles (juce::File::findDirectories, false))
        {
            const auto pid = dir.getFileName().getLargeIntValue();
            if (pid <= 0 || dir.getFileName() != juce::String (pid))
                continue;
            // /proc/<pid>/stat: "pid (name) state ppid ..."; the name may hold spaces, so read after its last ')'. Trimmed
            // (round 191p): fromTokens keeps the empty token before the leading space, which made [1] the state letter, so
            // no helper was ever found here
            const auto stat = dir.getChildFile ("stat").loadFileAsString();
            const auto rest = juce::StringArray::fromTokens (stat.fromLastOccurrenceOf (")", false, false).trim(), " ", "");
            if (rest.size() > 1)
                parentOf.emplace_back ((std::int64_t) pid, rest[1].getLargeIntValue());
        }
        const auto self = (std::int64_t) getpid();
   #endif
        // the descendants, breadth first (a pid seen once only: a recycled pid cannot loop)
        std::vector<std::int64_t> frontier { self };
        while (! frontier.empty() && children.size() < 256)
        {
            std::vector<std::int64_t> next;
            for (const auto& [pid, parent] : parentOf)
                if (pid != self && std::find (frontier.begin(), frontier.end(), parent) != frontier.end()
                    && std::find (children.begin(), children.end(), pid) == children.end())
                {
                    children.push_back (pid);
                    next.push_back (pid);
                }
            frontier = std::move (next);
        }
    }
    for (auto it = children.begin(); it != children.end();)
    {
        auto alive = false;
   #if JUCE_WINDOWS
        if (const auto h = OpenProcess (PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD) *it))
        {
            DWORD code = 0;
            alive = GetExitCodeProcess (h, &code) && code == STILL_ACTIVE; // (round 191p: an ended helper is dropped)
            PROCESS_MEMORY_COUNTERS counters {};
            if (alive && GetProcessMemoryInfo (h, &counters, sizeof (counters)))
                total += (std::int64_t) counters.WorkingSetSize;
            CloseHandle (h);
        }
   #else
        const auto fields = juce::StringArray::fromTokens (juce::File ("/proc/" + juce::String (*it) + "/statm").loadFileAsString(), " ", "");
        alive = fields.size() > 1; // (round 191p: an ended helper is dropped)
        if (alive)
            total += (std::int64_t) fields[1].getLargeIntValue() * 4096;
   #endif
        it = alive ? it + 1 : children.erase (it);
    }
    treeChildren = (int) children.size();
#endif
    return total;
}

// --- round 190ss (#306): the working time panel ----------------------------------------------------------------------
namespace lynx::toolbar
{
juce::String WorkTimePanel::format (double seconds)
{
    const auto s = (long long) juce::jmax (0.0, seconds);
    return juce::String (s / 3600) + ":" + juce::String ((s / 60) % 60).paddedLeft ('0', 2) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
}

void WorkTimePanel::update()
{
    const auto t = format (totalSeconds != nullptr ? totalSeconds() : 0.0);
    const auto s = format (sessionSeconds != nullptr ? sessionSeconds() : 0.0);
    if (t != total || s != session)
    {
        total = t;
        session = s;
        repaint();
    }
}

void WorkTimePanel::visibilityChanged()
{
    // one tick a second, only while it is on the screen (round 190ss: nothing costs paint when the panel is hidden)
    if (isShowing())
    {
        update();
        if (! isTimerRunning())
            startTimer (1000);
    }
    else
        stopTimer();
}

void WorkTimePanel::paint (juce::Graphics& g)
{
    using namespace theme;
    if (total.isEmpty()) // (painted before its first tick: off screen, a picture)
    {
        total = format (totalSeconds != nullptr ? totalSeconds() : 0.0);
        session = format (sessionSeconds != nullptr ? sessionSeconds() : 0.0);
    }
    const auto area = getLocalBounds();
    g.setColour (colour::bg1);
    g.fillRoundedRectangle (area.toFloat(), radius::md);
    auto r = area.reduced (6, 2);
    const auto twoRows = r.getHeight() >= 40;
    if (twoRows)
    {
        g.setColour (colour::textSecondary);
        g.setFont (font (type::caption - 2.0f, true));
        g.drawText (tr ("WORKING TIME"), r.removeFromTop (12), juce::Justification::centredLeft, true);
    }
    const auto bottom = twoRows ? r.removeFromBottom (12) : juce::Rectangle<int>();
    g.setColour (colour::textPrimary);
    auto readout = monoFont (juce::jmin (20.0f, (float) r.getHeight() * 0.8f));
    for (int i = 0; i < 8 && textcache::stringWidth (readout, total) > (float) r.getWidth(); ++i)
        readout = readout.withHeight (readout.getHeight() * 0.9f);
    g.setFont (readout);
    g.drawText (total, r, twoRows ? juce::Justification::centredLeft : juce::Justification::centred, false);
    if (twoRows)
    {
        g.setColour (colour::textSecondary);
        g.setFont (font (type::caption - 2.0f));
        g.drawText (tr ("since save {0}", { session }), bottom, juce::Justification::centredLeft, true);
    }
}

void WorkTimePanel::mouseDown (const juce::MouseEvent&)
{
    if (onMenu != nullptr)
        onMenu();
}

ui::Hint WorkTimePanel::hintAt (juce::Point<int>)
{
    return { tr ("Working time: how long this project has been open, summed over its saves (Project info)  [LMB] [RMB] menu"),
             tr ("{0} (since the last save {1})", { total, session }), false, true };
}

// --- round 190ss (#352): the pinned actions ----------------------------------------------------------------------------
void PinnedBar::setPins (const std::vector<toolbarlayout::Pin>& pins, std::vector<int> indices)
{
    juce::StringArray n, i;
    std::vector<juce::Colour> c;
    notes.clearQuick(); // (#553: only the tooltip shows them)
    for (const auto& p : pins)
    {
        n.add (lynx::utf8text::toJuce (p.name));
        notes.add (lynx::utf8text::toJuce (p.info));
        i.add (lynx::utf8text::toJuce (p.id));
        c.push_back (p.colour != 0 ? juce::Colour (p.colour) : juce::Colours::transparentBlack);
    }
    if (indices.size() != pins.size())
    {
        indices.resize (pins.size());
        for (std::size_t k = 0; k < indices.size(); ++k)
            indices[k] = (int) k;
    }
    if (n == names && i == ids && indices == pinIndex)
    {
        if (c != colours) // (round 190xm, #430: only a colour changed)
        {
            colours = std::move (c);
            repaint();
        }
        return;
    }
    names = n;
    ids = i;
    colours = std::move (c);
    pinIndex = std::move (indices);
    states.assign ((std::size_t) names.size(), {});
    hover = pressed = -1;
    layoutChips();
    repaint();
    if (onWantStates != nullptr && isShowing())
        onWantStates();
}

void PinnedBar::setRows (int r)
{
    if (r == rows)
        return;
    rows = juce::jlimit (1, 2, r);
    layoutChips();
    repaint();
}

void PinnedBar::setStates (std::vector<State> s)
{
    s.resize ((std::size_t) names.size());
    bool same = s.size() == states.size(), sameKeys = same;
    for (std::size_t i = 0; same && i < s.size(); ++i)
        same = s[i].enabled == states[i].enabled && s[i].lit == states[i].lit && s[i].keys == states[i].keys;
    for (std::size_t i = 0; sameKeys && i < s.size(); ++i)
        sameKeys = s[i].keys == states[i].keys;
    states = std::move (s);
    if (! sameKeys) // (#425: a shortcut changes the chip's width)
        layoutChips();
    if (! same)
        repaint();
}

void PinnedBar::setPages (int count, int shown, juce::StringArray n)
{
    count = juce::jlimit (1, toolbarlayout::maxPinPages, count);
    shown = juce::jlimit (0, count - 1, shown);
    if (count == pageCount && shown == pageShown && n == pageNames)
        return;
    pageCount = count;
    pageShown = shown;
    pageNames = std::move (n);
    layoutChips();
    repaint();
}

void PinnedBar::setShowKeys (bool on)
{
    if (on == showKeys)
        return;
    showKeys = on;
    layoutChips();
    repaint();
}

static juce::Font chipFont() { return theme::font (theme::type::small); }
static juce::Font chipLitFont() { return chipFont().boldened(); } // (issue #588: a lit pin's name)
static juce::Font chipKeyFont() { return theme::font (theme::type::caption); } // (round 190xm, #425)

static int chipWidth (const juce::String& name)
{
    // (issue #588: with the lit pin's cue every pin has its bold name's room, so a pin turning on never moves the others)
    return juce::jlimit (36, 220, juce::roundToInt (textcache::stringWidth (discover::litPinCue ? chipLitFont() : chipFont(), name)) + 18);
}

// round 190xm (#425): the room the shortcut takes after the name (its text, a pixel or two to spare, and the gap before it;
// 0: none). The text's own room is chipKeyWidth - 8.
static int chipKeyWidth (const juce::String& keys)
{
    return keys.isEmpty() ? 0 : (int) std::ceil (textcache::stringWidth (chipKeyFont(), keys)) + 2 + 8;
}

// round 190xm: the row's caption and the room before the first chip (64 px, more for a longer translation: "ANGEHEFTET")
int PinnedBar::captionLead() const
{
    return juce::jmax (64, (int) std::ceil (textcache::stringWidth (theme::font (theme::type::caption - 1.0f, true), tr ("PINNED"))) + 2 + 22);
}

// the page control's width for `count` pages (#458): two arrows and the page numbers (from 7 pages: "3/12" instead)
static int pageControlWidthFor (int count, int rows)
{
    if (count <= 1)
        return 0;
    if (rows == 2)
        return 40;
    const auto numbers = count <= 6 ? count * 20 : juce::roundToInt (textcache::stringWidth (chipKeyFont(), "16/16")) + 12;
    return 18 + 2 + numbers + 2 + 18;
}

int PinnedBar::pageControlWidth() const { return pageControlWidthFor (pageCount, rows); }

// round 193b (#561): the shortcuts a chip shows: all of them, or, where the row has no room for that, the first and "..."
// (the tooltip has the whole list)
static juce::String firstKeys (const juce::String& keys)
{
    const auto first = keys.upToFirstOccurrenceOf ("   ", false, false);
    return first.length() == keys.length() ? keys : first + juce::String::fromUTF8 (" \xe2\x80\xa6");
}

juce::String PinnedBar::keysShown (int chip) const
{
    if (! juce::isPositiveAndBelow (chip, (int) states.size()))
        return {};
    const auto& keys = states[(std::size_t) chip].keys;
    return everyKey ? keys : firstKeys (keys);
}

int PinnedBar::idealWidth (int) const
{
    const auto lead = rows == 1 && caption ? captionLead() : 0; // (the row's "PINNED" caption)
    const auto pagesW = pageControlWidth() > 0 ? pageControlWidth() + 6 : 0;
    const auto keyW = [this] (int i) { return showKeys && i < (int) states.size() ? chipKeyWidth (states[(std::size_t) i].keys) : 0; };
    if (rows == 1)
    {
        auto w = lead + pagesW;
        for (int i = 0; i < names.size(); ++i)
            w += chipWidth (names[i]) + keyW (i) + 6;
        return names.isEmpty() ? 120 + pagesW : w;
    }
    // two rows: the chips in order, top, bottom, top...
    int top = 0, bottom = 0;
    for (int i = 0; i < names.size(); ++i)
        (i % 2 == 0 ? top : bottom) += chipWidth (names[i]) + keyW (i) + 4;
    return names.isEmpty() ? 120 + pagesW : juce::jmax (60, juce::jmax (top, bottom) + pagesW);
}

void PinnedBar::resized() { layoutChips(); }

// Every shortcut where the chips have room for them; else the first of each (a pin never leaves the row, or loses its first
// shortcut, for another one's second)
void PinnedBar::layoutChips()
{
    layoutChips (true);
    if (std::none_of (states.begin(), states.end(), [] (const State& s) { return s.keys.contains ("   "); }) || ! showKeys)
        return;
    const auto left = std::count (keyShown.begin(), keyShown.end(), false);
    if (firstCut < 0 && left == std::count_if (states.begin(), states.end(), [] (const State& s) { return s.keys.isEmpty(); }))
        return;
    layoutChips (false);
}

void PinnedBar::layoutChips (bool allKeys)
{
    everyKey = allKeys;
    chips.clear();
    keyShown.clear();
    moreChip = {};
    pageArea = {};
    pageParts.clear();
    firstCut = -1;
    const auto h = rows == 1 ? juce::jmin (24, getHeight() - 4) : juce::jmax (12, (getHeight() - 6) / 2);
    const auto lead = rows == 1 && caption ? captionLead() : 0;
    // #458: the page control at the right end (arrows round a page's number), the chips left of it
    auto room = getWidth();
    if (const auto pw = pageControlWidth(); pw > 0)
    {
        room = juce::jmax (lead + 40, getWidth() - pw - 6);
        pageArea = { getWidth() - pw - 2, rows == 1 ? (getHeight() - h) / 2 : 2, pw, rows == 1 ? h : getHeight() - 4 };
        auto r = pageArea;
        if (rows == 1)
        {
            pageParts.push_back ({ -10, r.removeFromLeft (18) });
            const auto next = r.removeFromRight (18);
            r.reduce (2, 0);
            if (pageCount <= 6)
                for (int p = 0; p < pageCount; ++p)
                    pageParts.push_back ({ -100 - p, r.removeFromLeft (20).reduced (1, 0) });
            else
                pageParts.push_back ({ -100 - pageShown, r });
            pageParts.push_back ({ -11, next });
        }
        else
        {
            auto top = r.removeFromTop (r.getHeight() / 2);
            pageParts.push_back ({ -10, top.removeFromLeft (top.getWidth() / 2).reduced (1) });
            pageParts.push_back ({ -11, top.reduced (1) });
            pageParts.push_back ({ -100 - pageShown, r.reduced (1) });
        }
    }
    int x = lead, x2 = 0;
    for (int i = 0; i < names.size(); ++i)
    {
        const auto keyW = showKeys ? chipKeyWidth (keysShown (i)) : 0;
        const auto full = chipWidth (names[i]) + keyW;
        // (a chip is never wider than the panel: a long name is squeezed or cut, so a panel never shows only a » chip;
        // round 190xm: a squeezed chip leaves its shortcut out first)
        const auto w = juce::jmin (full, juce::jmax (36, room - lead - (names.size() > 1 ? 30 : 0)));
        keyShown.push_back (keyW > 0 && w == full);
        if (rows == 1)
        {
            chips.push_back ({ x, (getHeight() - h) / 2, w, h });
            x += w + 6;
        }
        else
        {
            auto& at = i % 2 == 0 ? x : x2;
            chips.push_back ({ at, i % 2 == 0 ? 2 : 4 + h, w, h });
            at += w + 4;
        }
    }
    // the chips that do not fit go into a "»" chip's menu at the right end (nothing hidden silently, as the toolbar's »)
    constexpr int moreWidth = 26;
    for (std::size_t i = 0; i < chips.size(); ++i)
        if (chips[i].getRight() > room - (i + 1 < chips.size() ? moreWidth + 4 : 0))
        {
            firstCut = (int) i;
            break;
        }
    if (firstCut >= 0)
    {
        const auto& last = chips[(std::size_t) firstCut];
        moreChip = { juce::jmin (last.getX(), room - moreWidth), last.getY(), moreWidth, last.getHeight() };
        if (rows == 2 && firstCut + 1 < (int) chips.size()) // (a two-row panel: the » on the row that ran out)
            moreChip.setX (room - moreWidth);
    }
}

juce::Rectangle<int> PinnedBar::chipBounds (int index) const
{
    return juce::isPositiveAndBelow (index, (int) chips.size()) && (firstCut < 0 || index < firstCut) ? chips[(std::size_t) index] : juce::Rectangle<int>();
}

int PinnedBar::chipAt (juce::Point<int> p) const
{
    for (std::size_t i = 0; i < chips.size(); ++i)
        if (chips[i].contains (p) && (firstCut < 0 || (int) i < firstCut))
            return (int) i;
    return -1;
}

int PinnedBar::pagePartAt (juce::Point<int> p) const
{
    for (const auto& [part, r] : pageParts)
        if (r.contains (p))
            return part;
    return -1;
}

juce::Rectangle<int> PinnedBar::pagePartBounds (int part) const
{
    for (const auto& [id, r] : pageParts)
        if (id == part)
            return r;
    return {};
}

bool PinnedBar::keyRoomForCheck (int chip) const
{
    if (! keyShownForCheck (chip) || ! juce::isPositiveAndBelow (chip, (int) states.size()))
        return false;
    const auto keys = keysShown (chip);
    return (float) (chipKeyWidth (keys) - 8) >= textcache::stringWidth (chipKeyFont(), keys) + 1.0f
           && chips[(std::size_t) chip].getWidth() >= chipWidth (names[chip]) + chipKeyWidth (keys);
}

float PinnedBar::flashLevelForCheck (int chip) const
{
    const auto pin = pinIndexOf (chip);
    const auto now = juce::Time::getMillisecondCounterHiRes();
    for (const auto& [index, start] : flashes)
        if (index == pin)
            return (float) juce::jlimit (0.0, 1.0, 1.0 - (now - start) / 1000.0);
    return 0.0f;
}

void PinnedBar::flash (int pin)
{
    // #438 (round 190xm): the chip lights in the accent and fades over a second (a timer only while a chip fades)
    flashes.erase (std::remove_if (flashes.begin(), flashes.end(), [pin] (const auto& f) { return f.first == pin; }), flashes.end());
    flashes.push_back ({ pin, juce::Time::getMillisecondCounterHiRes() });
    if (! isTimerRunning())
        startTimerHz (30);
    repaint();
}

void PinnedBar::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounterHiRes();
    flashes.erase (std::remove_if (flashes.begin(), flashes.end(), [now] (const auto& f) { return now - f.second >= 1000.0; }), flashes.end());
    if (flashes.empty())
        stopTimer();
    for (std::size_t i = 0; i < chips.size(); ++i) // (only the chips that fade, and the one that just stopped)
        repaint (chips[i].expanded (2));
}

static void drawPageArrow (juce::Graphics& g, juce::Rectangle<float> r, bool left, juce::Colour c)
{
    const auto centre = r.getCentre();
    juce::Path p;
    const auto s = 3.5f;
    if (left)
        p.addTriangle (centre.x + s * 0.6f, centre.y - s, centre.x + s * 0.6f, centre.y + s, centre.x - s * 0.7f, centre.y);
    else
        p.addTriangle (centre.x - s * 0.6f, centre.y - s, centre.x - s * 0.6f, centre.y + s, centre.x + s * 0.7f, centre.y);
    g.setColour (c);
    g.fillPath (p);
}

void PinnedBar::paint (juce::Graphics& g)
{
    using namespace theme;
    if (rows == 1 && caption)
    {
        if (framed) // the Grouped look: the row is one more raised frame
        {
            g.setColour (colour::bg4.withAlpha (0.45f));
            g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f, 1.0f), radius::md);
            g.setColour (colour::borderStrong);
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (2.5f, 1.5f), radius::md, 1.0f);
        }
        g.setColour (colour::textSecondary);
        g.setFont (font (type::caption - 1.0f, true));
        g.drawText (tr ("PINNED"), juce::Rectangle<int> (10, 0, captionLead() - 12, getHeight()), juce::Justification::centredLeft, true);
    }
    // #458: the page control (‹ 1 2 3 ›): the shown page's number lit in the accent, as a lit pin
    for (const auto& [part, r] : pageParts)
    {
        const auto box = r.toFloat().reduced (0.5f);
        const auto under = hover == part || dragPage == part;
        if (part <= -100)
        {
            const auto page = -100 - part;
            const auto current = page == pageShown;
            g.setColour (current ? colour::accentMuted : (under ? colour::bg5 : colour::bg3));
            g.fillRoundedRectangle (box, radius::sm);
            g.setColour (current || dragPage == part ? colour::accent : colour::borderStrong);
            g.drawRoundedRectangle (box, radius::sm, 1.0f);
            g.setColour (current || under ? colour::textPrimary : colour::textSecondary);
            g.setFont (chipKeyFont());
            const auto text = pageCount > 6 || rows == 2 ? juce::String (pageShown + 1) + "/" + juce::String (pageCount) : juce::String (page + 1);
            g.drawFittedText (text, r, juce::Justification::centred, 1, 1.0f);
        }
        else
        {
            if (under)
            {
                g.setColour (colour::bg5);
                g.fillRoundedRectangle (box, radius::sm);
            }
            drawPageArrow (g, box, part == -10, under ? colour::textPrimary : colour::textSecondary);
        }
    }
    g.setFont (chipFont());
    if (names.isEmpty()) // (the panel shown with nothing pinned yet: how to pin; #458: an empty page says so)
    {
        g.setColour (colour::textSecondary);
        auto area = getLocalBounds().reduced (4, 2).withTrimmedLeft (rows == 1 && caption ? captionLead() : 0);
        if (! pageArea.isEmpty())
            area.setRight (pageArea.getX() - 4);
        g.drawFittedText (pageCount > 1 ? tr ("This page is empty: pin actions from the command palette") : tr ("Pin actions from the command palette"), area,
                          rows == 1 && caption ? juce::Justification::centredLeft : juce::Justification::centred, 2, 1.0f);
        return;
    }
    const auto now = flashes.empty() ? 0.0 : juce::Time::getMillisecondCounterHiRes();
    for (std::size_t i = 0; i < chips.size(); ++i)
    {
        const auto r = chips[i];
        if (firstCut >= 0 && (int) i >= firstCut)
        {
            // the "»" chip: what did not fit
            g.setColour (hover == -2 ? colour::bg5 : colour::bg3);
            g.fillRoundedRectangle (moreChip.toFloat().reduced (0.5f), radius::sm);
            g.setColour (colour::borderStrong);
            g.drawRoundedRectangle (moreChip.toFloat().reduced (0.5f), radius::sm, 1.0f);
            icons::draw (g, Icon::overflow, moreChip.toFloat().withSizeKeepingCentre (14.0f, 14.0f), colour::textSecondary);
            break;
        }
        const auto st = i < states.size() ? states[i] : State {};
        const auto under = (int) i == hover && st.enabled;
        auto box = r.toFloat().reduced (0.5f);
        if (dragging && (int) i == pressed)
            box = box.translated (0.0f, 1.0f);
        // #430: the pin's own colour tints the chip and marks its left edge (lit: the accent's fill, the colour's edge)
        const auto own = i < colours.size() ? colours[i] : juce::Colours::transparentBlack;
        const auto coloured = ! own.isTransparent();
        auto fill = st.lit ? colour::accentMuted : (under ? colour::bg5 : colour::bg3);
        if (coloured && ! st.lit)
            fill = fill.interpolatedWith (own.withAlpha (1.0f), under ? 0.42f : 0.30f);
        g.setColour (fill);
        g.fillRoundedRectangle (box, radius::sm);
        // #438: a run lights the chip in the accent and fades it out (~1 s)
        float level = 0.0f;
        if (! flashes.empty())
            for (const auto& [pin, start] : flashes)
                if (pin == pinIndexOf ((int) i))
                    level = (float) juce::jlimit (0.0, 1.0, 1.0 - (now - start) / 1000.0);
        if (level > 0.0f)
        {
            g.setColour (colour::accent.withAlpha (0.85f * level * level));
            g.fillRoundedRectangle (box, radius::sm);
        }
        // issue #588: a lit pin's own cue besides the colour, a 3 px accent bar at its left edge (the pin's colour stripe
        // right of it) and its name in bold
        const auto cue = st.lit && discover::litPinCue;
        if (coloured || cue)
        {
            g.saveState();
            juce::Path clip;
            clip.addRoundedRectangle (box, radius::sm);
            g.reduceClipRegion (clip);
            if (coloured)
            {
                g.setColour (own.withAlpha (st.enabled ? 1.0f : colour::disabledAlpha)); // (round 191d, NOTES-SWEEP C8; was 0.5)
                g.fillRect (box.withWidth (4.0f).translated (cue ? 3.0f : 0.0f, 0.0f));
            }
            if (cue)
            {
                g.setColour (colour::accent);
                g.fillRect (box.withWidth (3.0f));
            }
            g.restoreState();
        }
        g.setColour (st.lit || level > 0.0f ? colour::accent : (coloured ? own.withAlpha (0.75f) : colour::borderStrong));
        g.drawRoundedRectangle (box, radius::sm, 1.0f);
        const auto light = fill.getPerceivedBrightness() > 0.62f && level < 0.3f; // (a light own colour: dark text)
        const auto textColour = light ? juce::Colours::black.withAlpha (st.enabled ? 0.85f : 0.45f)
                                      : (! st.enabled ? colour::textDisabled : st.lit || under || level > 0.0f ? colour::textPrimary : colour::textPrimary.withAlpha (0.88f));
        auto text = r.reduced (8, 0); // (the colour's 4 px stripe sits in the left padding)
        // #425: the shortcut after the name, dimmer (as the command palette's right column)
        if (i < keyShown.size() && keyShown[i])
        {
            const auto keyText = keysShown ((int) i);
            const auto keyArea = text.removeFromRight (chipKeyWidth (keyText) - 8);
            text.removeFromRight (8);
            g.setFont (chipKeyFont());
            g.setColour (light ? juce::Colours::black.withAlpha (0.6f) : (st.enabled ? colour::textSecondary : colour::textDisabled));
            g.drawText (keyText, keyArea.withTrimmedLeft (-4), juce::Justification::centredRight, false); // (right-aligned: half the gap spare)
            g.setFont (chipFont());
        }
        g.setColour (textColour);
        if (cue)
            g.setFont (chipLitFont());
        g.drawFittedText (names[(int) i], text, juce::Justification::centred, 1, 1.0f);
        if (cue)
            g.setFont (chipFont());
    }
    if (dragging && dragTo >= 0 && dragTo <= (int) chips.size() && ! chips.empty() && dragPage == -1)
    {
        const auto x = dragTo < (int) chips.size() ? chips[(std::size_t) dragTo].getX() - 3 : chips.back().getRight() + 3;
        g.setColour (colour::accent);
        g.fillRect (x - 1, 2, 2, getHeight() - 4);
    }
}

void PinnedBar::mouseEnter (const juce::MouseEvent& e)
{
    if (onWantStates != nullptr)
        onWantStates();
    mouseMove (e);
}

void PinnedBar::mouseMove (const juce::MouseEvent& e)
{
    auto at = moreChip.contains (e.getPosition()) ? -2 : chipAt (e.getPosition());
    if (at == -1)
        at = pagePartAt (e.getPosition());
    if (at != hover)
    {
        hover = at;
        repaint();
    }
}

void PinnedBar::mouseExit (const juce::MouseEvent&)
{
    if (hover != -1)
    {
        hover = -1;
        repaint();
    }
}

void PinnedBar::mouseDown (const juce::MouseEvent& e)
{
    if (moreChip.contains (e.getPosition()))
    {
        if (onMore != nullptr)
            onMore (firstCut);
        return;
    }
    if (const auto part = pagePartAt (e.getPosition()); part != -1) // #458
    {
        if (e.mods.isPopupMenu())
        {
            if (onPageMenu != nullptr)
                onPageMenu();
        }
        else if (onPage != nullptr)
            onPage (part == -10 ? (pageShown + pageCount - 1) % pageCount : part == -11 ? (pageShown + 1) % pageCount
                    : pageCount > 6 || rows == 2 ? (pageShown + 1) % pageCount : -100 - part); // (a "3/12" box: the next one)
        return;
    }
    const auto at = chipAt (e.getPosition());
    if (e.mods.isPopupMenu())
    {
        if (at >= 0 && onMenu != nullptr)
            onMenu (pinIndexOf (at));
        else if (at < 0 && onBarMenu != nullptr)
            onBarMenu();
        return;
    }
    pressed = at;
    dragging = false;
    dragTo = -1;
    dragPage = -1;
}

void PinnedBar::mouseDrag (const juce::MouseEvent& e)
{
    if (pressed < 0 || (! dragging && e.getDistanceFromDragStart() < 5))
        return;
    dragging = true;
    // #458: over a page's number (not the shown one), the pin goes to that page
    auto page = pagePartAt (e.getPosition());
    if (page > -100 || -100 - page == pageShown || pageCount > 6 || rows == 2)
        page = -1;
    int to = (int) chips.size();
    for (std::size_t i = 0; i < chips.size(); ++i)
        if (e.x < chips[i].getCentreX())
        {
            to = (int) i;
            break;
        }
    if (to != dragTo || page != dragPage)
    {
        dragTo = to;
        dragPage = page;
        repaint();
    }
}

void PinnedBar::mouseUp (const juce::MouseEvent& e)
{
    const auto from = pressed;
    pressed = -1;
    if (dragging)
    {
        dragging = false;
        const auto to = dragTo, page = dragPage;
        dragTo = dragPage = -1;
        repaint();
        if (page <= -100)
        {
            if (onPinToPage != nullptr)
                onPinToPage (pinIndexOf (from), -100 - page);
            return;
        }
        if (onMove != nullptr && to >= 0 && to != from && to != from + 1)
            onMove (from, to > from ? to - 1 : to);
        return;
    }
    if (from >= 0 && from == chipAt (e.getPosition()) && ! e.mods.isPopupMenu() && onRun != nullptr)
    {
        if (juce::isPositiveAndBelow (from, (int) states.size()) && ! states[(std::size_t) from].enabled)
            return;
        onRun (pinIndexOf (from));
    }
}

void PinnedBar::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    // #458: the wheel over the page control turns the pages
    if (pageCount > 1 && pageArea.expanded (2).contains (e.getPosition()) && onPage != nullptr)
    {
        const auto delta = std::abs (wheel.deltaY) >= std::abs (wheel.deltaX) ? wheel.deltaY : -wheel.deltaX;
        if (delta != 0.0f)
            onPage ((pageShown + ((delta > 0.0f) != wheel.isReversed ? pageCount - 1 : 1)) % pageCount);
        return;
    }
    juce::Component::mouseWheelMove (e, wheel);
}

ui::Hint PinnedBar::hintAt (juce::Point<int> p)
{
    if (moreChip.contains (p))
        return { tr ("More pinned actions: the ones this row has no room for"), {}, false, true };
    if (const auto part = pagePartAt (p); part != -1) // #458
    {
        const auto pageText = [this] (int page) {
            const auto name = pageNames[page];
            return tr ("Page {0} of {1}", { juce::String (page + 1), juce::String (pageCount) }) + (name.isNotEmpty() ? ": " + name : juce::String());
        };
        if (part == -10 || part == -11)
            return { (part == -10 ? tr ("Previous pin page") : tr ("Next pin page")) + "  " + tr ("[LMB] [Wheel] turn the page  [RMB] pages menu"), pageText (pageShown), false, true };
        return { pageText (-100 - part) + "  " + tr ("[LMB] show  drag a pin here to move it  [RMB] pages menu"), {}, false, true };
    }
    const auto at = chipAt (p);
    if (at < 0)
        return { tr ("Pinned actions: right-click a row of the command palette › Pin to toolbar to add one  [RMB] pinned actions menu"), {}, false, true };
    const auto st = juce::isPositiveAndBelow (at, (int) states.size()) ? states[(std::size_t) at] : State {};
    if (! st.enabled)
        return { tr ("{0}: can't run now", { names[at] }) + (st.why.isNotEmpty() ? " (" + st.why + ")" : juce::String()), {}, false, true };
    // #425: its shortcut in the hint too (the chip may have no room for it)
    const auto value = st.keys.isNotEmpty() ? (st.lit ? tr ("on") + "   " : juce::String()) + st.keys : (st.lit ? tr ("on") : juce::String());
    return { tr ("Pinned: {0}  [LMB] run  drag to move  [RMB] rename, unpin", { names[at] }), value, false, true };
}

juce::String PinnedBar::quickTipAt (juce::Point<int> p, juce::Rectangle<int>& target) const
{
    const auto at = chipAt (p);
    if (at < 0 || dragging)
        return {};
    target = chips[(std::size_t) at];
    const auto st = juce::isPositiveAndBelow (at, (int) states.size()) ? states[(std::size_t) at] : State {};
    const auto name = names[at] + (st.function.isNotEmpty() && st.function != names[at] ? " (" + st.function + ")" : juce::String());
    // (every shortcut, one key cap each, #561; the user's note on lines of its own, #553)
    return name + (st.keys.isEmpty() ? juce::String() : "\t" + st.keys.replace ("   ", "\t"))
           + (notes[at].isEmpty() ? juce::String() : juce::String::charToString (ui::quickTipNote) + notes[at]);
}

// --- Live's Loop Start / Loop Length boxes (round 190yl, audit C-liveArrangement 2c7ece) ------------------------------------

LoopField::LoopField (AudioEngine& e, Kind k) : engine (e), kind (k)
{
    setRepaintsOnMouseActivity (true);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    setTitle (k == Kind::start ? tr ("Loop Start") : tr ("Loop Length"));
    setComponentID (k == Kind::start ? "liveLoopStart" : "liveLoopLength");
}

juce::String LoopField::format (std::int64_t ticks, bool length, std::int64_t bar, std::int64_t beat)
{
    bar = std::max<std::int64_t> (1, bar);
    beat = std::max<std::int64_t> (1, beat);
    const auto sixteenth = std::max<std::int64_t> (1, ppq / 4);
    ticks = std::max<std::int64_t> (0, ticks);
    const auto bars = ticks / bar, inBar = ticks % bar;
    const auto beats = inBar / beat, sixteenths = (inBar % beat) / sixteenth;
    const auto base = length ? 0 : 1;
    return juce::String (bars + base) + ". " + juce::String (beats + base) + ". " + juce::String (sixteenths + base);
}

std::optional<std::int64_t> LoopField::parse (const juce::String& text, bool length, std::int64_t bar, std::int64_t beat)
{
    auto parts = juce::StringArray::fromTokens (text.trim(), ".:, ", {});
    parts.removeEmptyStrings();
    if (parts.isEmpty() || parts.size() > 3)
        return std::nullopt;
    const auto base = length ? 0 : 1;
    std::int64_t numbers[3] { base, base, base };
    for (int i = 0; i < parts.size(); ++i)
    {
        if (! parts[i].containsOnly ("0123456789"))
            return std::nullopt;
        numbers[i] = parts[i].getLargeIntValue();
        if (numbers[i] < base)
            return std::nullopt;
    }
    const auto sixteenth = std::max<std::int64_t> (1, ppq / 4);
    return (numbers[0] - base) * std::max<std::int64_t> (1, bar) + (numbers[1] - base) * std::max<std::int64_t> (1, beat)
         + (numbers[2] - base) * sixteenth;
}

std::int64_t LoopField::value() const
{
    const auto& song = engine.getSong();
    if (! song.hasLoop()) // (Live always has a loop brace: shown as bar 1, four bars, until it is set)
        return kind == Kind::start ? 0 : 4 * song.barTicks();
    return kind == Kind::start ? song.loopStart : song.loopEnd - song.loopStart;
}

void LoopField::set (std::int64_t ticks)
{
    const auto& song = engine.getSong();
    const auto start = song.hasLoop() ? song.loopStart : 0, length = song.hasLoop() ? song.loopEnd - song.loopStart : 4 * song.barTicks();
    const auto newStart = kind == Kind::start ? std::max<std::int64_t> (0, ticks) : start;
    const auto newLength = kind == Kind::length ? std::max<std::int64_t> (ppq / 4, ticks) : length;
    if (song.hasLoop() && newStart == song.loopStart && newStart + newLength == song.loopEnd)
        return;
    engine.editSong (undonames::Action::timeSelection, [newStart, newLength] (Song& s) {
        s.loopStart = newStart;
        s.loopEnd = newStart + newLength;
    });
    update();
}

juce::String LoopField::textForSnapshot() const
{
    const auto& song = engine.getSong();
    return format (value(), kind == Kind::length, song.barTicks(), song.beatTicks());
}

void LoopField::update()
{
    if (const auto t = textForSnapshot(); t != shown)
    {
        shown = t;
        repaint();
    }
}

void LoopField::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds();
    const auto text = textForSnapshot(); // (what update() compares; read here too so the first paint has it)
    paintLiveBox (g, area, isMouseOver());
    if (engine.getSong().hasLoop())
        paintLiveText (g, text, area.withTrimmedRight (4), false, juce::Justification::centredRight);
    else
    {
        g.setColour (live::text.withMultipliedAlpha (theme::colour::disabledAlpha));
        g.setFont (theme::font (theme::type::caption));
        g.drawFittedText (text, area.withTrimmedRight (4).reduced (3, 0), juce::Justification::centredRight, 1, 1.0f);
    }
}

void LoopField::mouseDown (const juce::MouseEvent& e)
{
    // the part under the mouse: the text is right-aligned "B. b. s", so the right third is the sixteenths
    const auto x = e.position.x / (float) juce::jmax (1, getWidth());
    dragPart = x < 0.55f ? 0 : x < 0.78f ? 1 : 2;
    dragFrom = value();
}

void LoopField::mouseDrag (const juce::MouseEvent& e)
{
    const auto& song = engine.getSong();
    const std::int64_t step = dragPart == 0 ? song.barTicks() : dragPart == 1 ? song.beatTicks() : ppq / 4;
    const auto steps = (std::int64_t) (-e.getDistanceFromDragStartY() / 6); // (one step every 6 px, up = more)
    set (dragFrom + steps * step);
}

void LoopField::mouseDoubleClick (const juce::MouseEvent&) { typeIn(); }

void LoopField::typeIn()
{
    const auto length = kind == Kind::length;
    auto* w = new juce::AlertWindow (length ? tr ("Loop Length") : tr ("Loop Start"), tr ("Bars. beats. sixteenths"), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("value", textForSnapshot().removeCharacters (" "));
    w->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<LoopField> (this), w, length] (int r) {
        if (r != 1 || safe == nullptr)
            return;
        const auto& song = safe->engine.getSong();
        if (const auto t = parse (w->getTextEditorContents ("value"), length, song.barTicks(), song.beatTicks()))
            safe->set (*t);
    }), true);
}

ui::Hint LoopField::hintAt (juce::Point<int>)
{
    return { kind == Kind::start ? tr ("Loop Start: drag up or down on the bars, beats or sixteenths; double-click to type")
                                 : tr ("Loop Length: drag up or down on the bars, beats or sixteenths; double-click to type"),
             {}, false, false };
}
} // namespace lynx::toolbar
