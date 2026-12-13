// Round 190xh (0.1.35, audit W2 gap #2): the smart tools' new detectors on synthetic audio: key (core/KeyDetect), onsets
// (core/OnsetDetect), tempo (core/TempoDetect), chords (core/ChordDetect) and the Chord lane's coverage rule. The
// accuracy itself is measured on the audit's datasets (tracker/audit/W2 sets, HANDOFF of round 190xh); these pin the
// behaviour on cases with a known answer.

#include "core/AudioFeatures.h"
#include "core/ChordDetect.h"
#include "core/ChordLaneOps.h"
#include "core/KeyDetect.h"
#include "core/OnsetDetect.h"
#include "core/TempoDetect.h"

namespace smart190xh
{
constexpr double rate = 44100.0;

// a soft additive tone (6 harmonics, 1/h) at MIDI `key`, added into `out` from `t0` for `len` seconds with short ramps
inline void addNote (std::vector<float>& out, int key, double t0, double len, float gain = 0.12f)
{
    const auto hz = 440.0 * std::pow (2.0, (key - 69) / 12.0);
    const auto a = (std::size_t) (t0 * rate), n = (std::size_t) (len * rate);
    for (std::size_t i = 0; i < n && a + i < out.size(); ++i)
    {
        const auto t = (double) i / rate;
        const auto env = std::min ({ 1.0, t / 0.01, (len - t) / 0.02 });
        double v = 0.0;
        for (int h = 1; h <= 6; ++h)
            v += std::sin (2.0 * 3.14159265358979 * hz * h * t) / h;
        out[a + i] += (float) (gain * env * v);
    }
}

// a click (a decaying noise burst) at `t`
inline void addHit (std::vector<float>& out, double t, float gain = 0.6f, unsigned seed = 1)
{
    seed = seed * 2654435761u + 1u;
    const auto a = (std::size_t) (t * rate);
    for (std::size_t i = 0; i < (std::size_t) (0.05 * rate) && a + i < out.size(); ++i)
    {
        // (xorshift32: an LCG's low bits repeat every few hundred samples, which sounds pitched)
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        const auto noise = (float) (seed >> 8) / 8388608.0f - 1.0f;
        out[a + i] += gain * noise * std::exp (-(float) i / (float) (0.008 * rate));
    }
}

// I IV V I cadences in `root` major / minor, a chord per second with its bass, `bars` times
inline std::vector<float> cadence (int root, bool minor, int times)
{
    std::vector<float> out ((std::size_t) (rate * 4.0 * times), 0.0f);
    const int third = minor ? 3 : 4;
    const std::array<std::array<int, 3>, 4> chords { { { 0, third, 7 }, { 5, 5 + (minor ? 3 : 4), 12 }, { 7, 11, 14 }, { 0, third, 7 } } };
    for (int k = 0; k < times * 4; ++k)
    {
        const auto& c = chords[(std::size_t) (k % 4)];
        for (const auto i : c)
            addNote (out, 60 + root + i, k, 1.0);
        addNote (out, 36 + root + c[0], k, 1.0, 0.18f);
    }
    return out;
}

inline lynx::features::Mono mono (const std::vector<float>& x) { return { x.data(), nullptr, x.size(), rate }; }
} // namespace smart190xh

TEST (smart190xh_key_of_cadences)
{
    using namespace smart190xh;
    namespace kd = lynx::keydetect;
    for (const auto& [root, minor] : std::vector<std::pair<int, bool>> { { 0, false }, { 7, false }, { 9, true }, { 2, true } })
    {
        const auto audio = cadence (root, minor, 3);
        const auto r = kd::detect (mono (audio));
        CHECK (r.key.has_value());
        if (r.key)
        {
            CHECK (r.key->root == root);
            CHECK (r.key->minor == minor);
        }
        // (a major cadence stands clear of its neighbours; a minor one with its raised leading tone is named right but
        // close to other keys: not sure, and Analyse sample says so)
        if (! minor)
        {
            CHECK (r.sure);
            CHECK (r.confidence > 0.35f);
        }
        CHECK (std::abs (r.tuningCents) < 10.0);
    }
    // nothing pitched: no key
    CHECK (! kd::detect (mono (std::vector<float> ((std::size_t) rate * 4, 0.0f))).key);
    std::vector<float> clicks ((std::size_t) rate * 4, 0.0f);
    for (int i = 0; i < 16; ++i)
        addHit (clicks, 0.25 * i, 0.6f, (unsigned) i + 3);
    const auto drums = kd::detect (mono (clicks));
    CHECK (! drums.key || ! drums.sure);
    // a single sustained note: not enough to name a key surely
    std::vector<float> one ((std::size_t) rate * 4, 0.0f);
    addNote (one, 57, 0.0, 4.0);
    CHECK (! kd::detect (mono (one)).sure);
}

TEST (smart190xh_key_tuning_estimate)
{
    using namespace smart190xh;
    // a cadence 30 cents sharp is still in its key, and the tuning is read
    auto audio = cadence (0, false, 2);
    std::vector<float> sharp (audio.size(), 0.0f);
    const auto ratio = std::pow (2.0, 30.0 / 1200.0);
    for (std::size_t i = 0; i < sharp.size(); ++i)
    {
        const auto at = (double) i * ratio; // (resampled: every pitch up 30 cents)
        const auto j = (std::size_t) at;
        if (j + 1 < audio.size())
            sharp[i] = (float) (audio[j] + (at - (double) j) * (audio[j + 1] - audio[j]));
    }
    const auto r = lynx::keydetect::detect (mono (sharp));
    CHECK (r.key && r.key->root == 0 && ! r.key->minor);
    CHECK (std::abs (r.tuningCents - 30.0) < 8.0);
}

TEST (smart190xh_onsets_find_hits_at_their_attack)
{
    using namespace smart190xh;
    namespace od = lynx::onsetdetect;
    std::vector<float> audio ((std::size_t) rate * 4, 0.0f);
    std::vector<double> at;
    for (int i = 0; i < 12; ++i)
    {
        const auto t = 0.2 + 0.3 * i + (i % 3) * 0.013;
        at.push_back (t);
        addHit (audio, t, i % 2 ? 0.25f : 0.7f, (unsigned) i + 1);
    }
    const auto found = od::detect (mono (audio));
    CHECK (found.size() == at.size());
    std::size_t near = 0;
    for (const auto t : at)
        for (const auto& o : found)
            if (std::abs ((double) o.frame / rate - t) < 0.010)
            {
                ++near;
                break;
            }
    CHECK (near == at.size());
    // a lower sensitivity never finds more; the strongest 6 are the loud hits
    od::Options low;
    low.sensitivity = 0.0;
    CHECK (od::detect (mono (audio), low).size() <= found.size());
    const auto six = od::strongest (found, 6);
    CHECK (six.size() == 6);
    for (std::size_t i = 1; i < six.size(); ++i)
        CHECK (six[i].frame > six[i - 1].frame); // (time order kept)
    std::size_t loud = 0;
    for (const auto& o : six)
        for (std::size_t i = 0; i < at.size(); i += 2)
            if (std::abs ((double) o.frame / rate - at[i]) < 0.010)
                ++loud;
    CHECK (loud == 6);
    // silence: nothing
    CHECK (od::detect (mono (std::vector<float> ((std::size_t) rate, 0.0f))).empty());
    CHECK (od::thresholdFor (1.0) < od::thresholdFor (0.0));
}

TEST (smart190xh_tempo_of_a_drum_loop)
{
    using namespace smart190xh;
    namespace td = lynx::tempodetect;
    for (const auto bpm : { 75.0, 90.0, 128.0, 140.0, 174.0 })
    {
        const auto beat = 60.0 / bpm;
        const auto seconds = beat * 32.0;
        std::vector<float> audio ((std::size_t) (seconds * rate) + 1, 0.0f);
        for (int b = 0; b < 32; ++b)
        {
            addHit (audio, b * beat, b % 2 ? 0.5f : 0.8f, (unsigned) b + 7);             // kick / snare
            addHit (audio, b * beat + beat / 2.0, 0.15f, (unsigned) b + 101);            // off-beat hat
        }
        td::Options o;
        o.snapToLength = false;
        const auto r = td::detect (audio.data(), nullptr, audio.size(), rate, o);
        // (drum and bass reads as its half time, as many listeners tap it: the prior is centred on 120 BPM)
        const auto heard = bpm > 160.0 && std::abs (r.bpm - bpm / 2.0) < 0.01 * bpm ? bpm / 2.0 : bpm;
        CHECK (std::abs (r.bpm - heard) < 0.01 * heard);
        if (std::abs (r.bpm - heard) >= 0.01 * heard)
            std::printf ("  smart190xh: %.1f BPM loop read as %.2f\n", bpm, r.bpm);
        CHECK (r.confidence > 0.3);
        // the cancel hook ends it with no tempo
        o.cancelled = [] { return true; };
        CHECK (td::detect (audio.data(), nullptr, audio.size(), rate, o).bpm <= 0.0);
    }
}

TEST (smart190xh_chords_of_a_progression)
{
    using namespace smart190xh;
    namespace cd = lynx::chorddetect;
    // silence, then C, Am, F, G (a second each), then silence
    std::vector<float> audio ((std::size_t) (rate * 6.0), 0.0f);
    const std::array<std::array<int, 4>, 4> chords { { { 48, 60, 64, 67 }, { 45, 60, 64, 69 }, { 41, 60, 65, 69 }, { 43, 62, 67, 71 } } };
    for (int k = 0; k < 4; ++k)
        for (const auto key : chords[(std::size_t) k])
            addNote (audio, key, 1.0 + k, 1.0, key < 50 ? 0.18f : 0.12f);
    const auto found = cd::detect (audio.data(), audio.size(), rate);
    CHECK (! found.empty());
    CHECK (found.front().start == 0.0);
    CHECK (std::abs (found.back().end - 6.0) < 1.0e-6);
    for (std::size_t i = 1; i < found.size(); ++i)
        CHECK (std::abs (found[i].start - found[i - 1].end) < 1.0e-9); // (gapless)
    // one chord per second
    const auto grid = cd::toGrid (found, 0.0, 6.0, 1.0);
    CHECK (grid.size() == 6);
    if (grid.size() == 6)
    {
        CHECK (grid[0].root == -1);
        CHECK (grid[1].root == 0 && ! grid[1].minor);
        CHECK (grid[2].root == 9 && grid[2].minor);
        CHECK (grid[3].root == 5 && ! grid[3].minor);
        CHECK (grid[4].root == 7 && ! grid[4].minor);
        CHECK (grid[5].root == -1);
    }
    // equal neighbours merged
    const std::vector<cd::Chord> same { { 0.0, 1.5, 2, false }, { 1.5, 4.0, 2, false } };
    CHECK (cd::toGrid (same, 0.0, 4.0, 1.0).size() == 1);
    CHECK (cd::detect (audio.data(), 100, rate).empty()); // (too short)
}

TEST (smart190xh_chord_lane_cover_rule)
{
    // a chord that only reaches into a step leaves it empty with a cover rule, and names it without one (the notes path)
    lynx::Song song;
    song.bpm = 120.0;
    const auto half = (std::int64_t) (2 * lynx::ppq); // half a 4/4 bar
    std::vector<lynx::chordlane::TimedNote> notes;
    for (const auto key : { 48, 52, 55 })
    {
        lynx::chordlane::TimedNote n;
        n.start = half - half / 5; // (a fifth into the first step)
        n.end = 2 * half;
        n.key = key;
        notes.push_back (n);
    }
    const auto loose = lynx::chordlane::detect (song, notes, 0, 2 * half, lynx::chordlane::Resolution::halfBar);
    const auto strict = lynx::chordlane::detect (song, notes, 0, 2 * half, lynx::chordlane::Resolution::halfBar, 0.5);
    CHECK (! loose.empty() && loose.front().start == 0);
    CHECK (strict.size() == 1 && strict.front().start == half && strict.front().root == 0);
}
