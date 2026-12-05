// Round 190vd (issue #399): a Morphine channel in Pattern mode, played by the live engine on a stand-in device.
//   FL (round 190vd, /mnt/e/lynx-work/morphine399_190vd/: FL 2026 command-line renders of FL's own "LED Machina 1 FG"
//   and "LED Simple But Nice MC"): Morphine's Polyphony list ("Mono", 2…32, A3) decides. "LED Machina 1 FG" is Mono
//   (A3 = 0, Glide mode "Held ST"): of a chord only the last note sounds, and a note's end returns the voice to the
//   nearest held key. A preset with voices plays the chord.
//   1. Poly: the chord's three keys sound. Mono: only the last one (as FL).
//   2. The notes deleted while they play (a preview click on the Piano roll's keys first, as the reporter edited): they
//      end where they were going to, the keyboard's lit keys go out, the channel falls silent; Stop clears everything
//      and Play again stays silent (the reporter: "still playing after pause and play, several keys lit").
// --round190vdtest <report>

#include "engine/Morphine399Test.h"

#include "engine/AudioEngine.h"

#include "core/LynxBanks.h"
#include "core/Morphine.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <mutex>

namespace lynx
{
namespace
{
constexpr double rate = 44100.0;

ChannelDef morphineChannel (bool mono)
{
    auto c = *banks::defaultChannel (InstrumentKind::morphine, "Morphine");
    auto& st = c.pluginState;
    const auto put = [&st] (int index, float v) {
        if (const auto at = morphineParamOffset (st, index); at >= 0)
            std::memcpy (st.data() + at, &v, 4);
    };
    put (3, mono ? 0.0f : 31.0f); // Polyphony: Mono / 32 voices
    put (2, mono ? 3.0f : 0.0f);  // Glide mode: Held ST (as "LED Machina 1 FG") / Bend VT
    return c;
}

// one Morphine channel, Pattern mode, 120 BPM: `keys` held over the whole one-bar pattern (the reporter's notes dragged
// over the 16 steps)
Song chordSong (bool mono, std::initializer_list<int> keys)
{
    Song s;
    s.bpm = 120.0;
    s.mixer = Song::defaultMixer (2);
    s.channels.push_back (morphineChannel (mono));
    s.channels.back().mixerTrack = 0;
    auto& p = s.patterns.emplace_back();
    for (const auto k : keys)
    {
        Note n;
        n.channel = 0;
        n.start = 0;
        n.length = 4 * ppq;
        n.key = k;
        n.velocity = 0.78f;
        p.notes.push_back (n);
    }
    s.mode = PlayMode::pattern;
    s.currentPattern = 0;
    return s;
}

// the energy of `x` at `hz` (Goertzel, Hann window)
double toneEnergy (const std::vector<float>& x, std::size_t from, std::size_t to, double hz)
{
    to = std::min (to, x.size());
    if (to <= from + 2)
        return 0.0;
    const auto n = (double) (to - from);
    const auto w = 2.0 * std::cos (2.0 * 3.141592653589793 * hz / rate);
    double s1 = 0.0, s2 = 0.0;
    for (auto i = from; i < to; ++i)
    {
        const auto hann = 0.5 - 0.5 * std::cos (2.0 * 3.141592653589793 * (double) (i - from) / n);
        const auto s0 = hann * (double) x[i] + w * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    return s1 * s1 + s2 * s2 - w * s1 * s2;
}

// a key's level: its fundamental, in either octave convention (dB)
double keyDb (const std::vector<float>& x, std::size_t from, std::size_t to, int key)
{
    const auto f = 440.0 * std::pow (2.0, (key - 69) / 12.0);
    return 10.0 * std::log10 (std::max ({ toneEnergy (x, from, to, f), toneEnergy (x, from, to, 2.0 * f), 1.0e-30 }));
}

double peakOf (const std::vector<float>& x, std::size_t from, std::size_t to)
{
    auto p = 0.0f;
    for (auto i = from; i < std::min (to, x.size()); ++i)
        p = std::max (p, std::abs (x[i]));
    return p;
}

int litCount (const NoteMask& m) { return std::popcount (m[0]) + std::popcount (m[1]); }

struct Rig
{
    std::mutex lock;
    bool on = false;
    std::vector<float> l;
    AudioEngine live { false };
    juce::String error;

    Rig()
    {
        if (const auto e = live.openStandInDevice (rate, 256, [this] (const juce::AudioBuffer<float>& b) {
                const std::lock_guard<std::mutex> g (lock);
                if (on)
                    for (int i = 0; i < b.getNumSamples(); ++i)
                        l.push_back (0.5f * (b.getReadPointer (0)[i] + b.getReadPointer (1)[i]));
            });
            e.isNotEmpty())
            error = "stand-in device: " + e;
    }
    ~Rig() { live.closeStandInDevice(); }
    void settle (int ms)
    {
        const auto start = juce::Time::getMillisecondCounter();
        while (juce::Time::getMillisecondCounter() - start < (juce::uint32) ms)
        {
            live.timerCallbackForTests();
            juce::Thread::sleep (5);
        }
    }
    std::size_t frames()
    {
        const std::lock_guard<std::mutex> g (lock);
        return l.size();
    }
    // waits until `seconds` of output were captured (false: the device stalled)
    bool until (double seconds)
    {
        const auto start = juce::Time::getMillisecondCounter();
        while (frames() < (std::size_t) (seconds * rate))
        {
            settle (2);
            if (juce::Time::getMillisecondCounter() - start > 120000)
                return false;
        }
        return true;
    }
    void capture (bool c)
    {
        const std::lock_guard<std::mutex> g (lock);
        on = c;
    }
    std::vector<float> taken()
    {
        const std::lock_guard<std::mutex> g (lock);
        return l;
    }
};
} // namespace

juce::String morphine399SelfTest (const std::function<void (const juce::String&)>& log, bool full)
{
    const auto say = [&log] (const juce::String& s) {
        if (log)
            log (s);
    };
    juce::StringArray fails;
    const auto check = [&] (bool ok, const juce::String& what) {
        say ((ok ? "ok   " : "FAIL ") + what);
        if (! ok)
            fails.add (what);
    };

    // 1. a chord: poly sounds every key, mono only the last one (FL's "LED Machina 1 FG" render, 0.5-3.5 s: the last key
    //    0 dB, the others -56 / -65 dB)
    for (const auto mono : { false, true })
    {
        Rig rig;
        if (rig.error.isNotEmpty())
            return "ERROR " + rig.error;
        rig.live.setSong (chordSong (mono, { 60, 64, 67 }));
        rig.live.setSelectedChannel (0);
        rig.settle (300);
        rig.capture (true);
        rig.live.play();
        if (! rig.until (1.6))
            return "ERROR the stand-in device stalled";
        rig.live.stop();
        const auto x = rig.taken();
        const auto a = (std::size_t) (0.5 * rate), b = (std::size_t) (1.5 * rate);
        const double k60 = keyDb (x, a, b, 60), k64 = keyDb (x, a, b, 64), k67 = keyDb (x, a, b, 67);
        const auto top = std::max ({ k60, k64, k67 });
        say (juce::String::formatted ("%s: key 60 %.1f, 64 %.1f, 67 %.1f dB (re the loudest)", mono ? "mono" : "poly", k60 - top, k64 - top, k67 - top));
        if (mono)
            check (k67 == top && k60 < top - 25.0 && k64 < top - 25.0, "mono (FL's Polyphony \"Mono\"): only the chord's last note sounds");
        else
            check (k60 > top - 20.0 && k64 > top - 20.0 && k67 > top - 20.0, "32 voices: the chord's three notes sound");
    }

    // 2. the notes deleted while they play
    struct Case
    {
        bool mono;
        double deleteAt; // seconds (the bar is 2 s)
        bool ahead = false; // render-ahead runs and the channel is not the selected one (rendered ahead until the preview)
    };
    std::vector<Case> cases { { true, 1.0 }, { false, 1.0 }, { true, 1.0, true } };
    if (full)
    {
        cases.insert (cases.end(), { { true, 1.99 }, { false, 1.99 }, { true, 3.4 } });
        for (const auto at : { 1.97, 1.98, 1.99, 2.0, 2.01, 3.99 })
            cases.push_back ({ true, at, true });
    }
    for (const auto& c : cases)
    {
        Rig rig;
        if (rig.error.isNotEmpty())
            return "ERROR " + rig.error;
        auto song = chordSong (c.mono, { 60, 64, 67 });
        if (c.ahead)
        {
            auto other = song.channels[0]; // a second channel, selected (the Morphine channel is rendered ahead)
            other.volume = 0.0f;
            song.channels.push_back (other);
            rig.live.setRenderAheadAlways (true);
        }
        rig.live.setSong (song);
        rig.live.setSelectedChannel (c.ahead ? 1 : 0);
        rig.settle (300);
        rig.capture (true);
        rig.live.play();
        const auto name = juce::String (c.mono ? "mono" : "poly") + ", deleted at " + juce::String (c.deleteAt, 2) + " s" + (c.ahead ? " (render-ahead)" : "");
        // the reporter's Piano roll: a click on its keys (a preview) while the pattern plays, then the notes deleted
        if (! rig.until (c.deleteAt - 0.4))
            return "ERROR the stand-in device stalled";
        rig.live.sendLiveNote (0, 72, 0.8f, true);
        if (! rig.until (c.deleteAt - 0.2))
            return "ERROR the stand-in device stalled";
        rig.live.sendLiveNote (0, 72, 0.0f, false);
        if (! rig.until (c.deleteAt))
            return "ERROR the stand-in device stalled";
        const auto litBefore = litCount (rig.live.soundingKeys (0));
        rig.live.editSong ([] (Song& s) { s.patterns[0].notes.clear(); });
        // where the deleted notes were going to end, one bar later: a chord the part rendered ahead had already started
        // when the edit came (up to a window before the wrap) plays to its end, as a note FL has started does
        const auto end = std::ceil (c.deleteAt / 2.0) * 2.0 + 2.0;
        if (! rig.until (end + 3.0))
            return "ERROR the stand-in device stalled";
        const auto litAfter = litCount (rig.live.soundingKeys (0));
        auto x = rig.taken();
        const auto playing = peakOf (x, (std::size_t) ((c.deleteAt - 0.5) * rate), (std::size_t) (c.deleteAt * rate));
        const auto tail = peakOf (x, (std::size_t) ((end + 2.5) * rate), (std::size_t) ((end + 3.0) * rate));
        say (juce::String::formatted ("%s: lit keys %d before, %d after; peak %.1f dB playing, %.1f dB 2.5 s after the notes' end", name.toRawUTF8(), litBefore,
                                      litAfter, 20.0 * std::log10 (std::max (1.0e-9, (double) playing)), 20.0 * std::log10 (std::max (1.0e-9, (double) tail))));
        check (litBefore > 0 && playing > 1.0e-3, name + ": the chord played");
        check (litAfter == 0, name + ": no key lit after the deleted notes' end");
        check (tail < playing * 1.0e-4, name + ": silent after the deleted notes' end (-80 dB)");
        // Stop, then Play again: nothing lit, nothing sounds
        rig.live.stop();
        rig.settle (200);
        check (litCount (rig.live.soundingKeys (0)) == 0, name + ": Stop: no key lit");
        const auto again = rig.frames();
        rig.live.play();
        if (! rig.until ((double) again / rate + 1.5))
            return "ERROR the stand-in device stalled";
        const auto litPlay = litCount (rig.live.soundingKeys (0));
        rig.live.stop();
        x = rig.taken();
        const auto replay = peakOf (x, again + (std::size_t) (0.3 * rate), x.size());
        say (juce::String::formatted ("%s: Play again: lit keys %d, peak %.1f dB", name.toRawUTF8(), litPlay, 20.0 * std::log10 (std::max (1.0e-9, (double) replay))));
        check (litPlay == 0 && replay < playing * 1.0e-4, name + ": Play again: silent, no key lit");
    }
    return fails.isEmpty() ? juce::String ("OK") : "ERROR " + fails.joinIntoString ("; ");
}
} // namespace lynx
