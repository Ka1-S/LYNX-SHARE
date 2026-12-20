// Round 190zk-C (0.1.35, B12 smart tools): slice preview before commit (core/OnsetDetect curve + pick, core/Slicer with a
// curve), the key's alternatives and the key per section (core/KeyDetect), the beat grid's phase and the analysis the
// "Analyse sample" panel draws (core/SampleAnalysis). Uses round 190xh's synthetic signals (Smart190xhTests.inc).

#include "core/KeyDetect.h"
#include "core/OnsetDetect.h"
#include "core/SampleAnalysis.h"
#include "core/Slicer.h"
#include "core/SliceStretch.h"
#include "core/TimeStretch.h"
#include "core/FruitySlicer2.h"

namespace tools190zkc
{
inline lynx::SampleData sampleOf (const std::vector<float>& x, double rate = 44100.0)
{
    lynx::SampleData s;
    s.sampleRate = rate;
    s.left = x;
    return s;
}
} // namespace tools190zkc

TEST (tools190zkc_slices_from_a_kept_curve_equal_the_one_call)
{
    using namespace smart190xh;
    // a drum-and-keys loop (kick, snare, hats, bass, chords): the slice count grows with the sensitivity, and the two-step
    // path is exact
    lynx::SampleData s;
    lynx::sampleanalysis::makeTestLoop (s, 100.0, 2, rate);
    std::vector<float> x (s.left);
    const auto curve = lynx::sliceCurve (s);
    std::size_t before = 0;
    for (const auto sens : { 0.0f, 0.2f, 0.5f, 0.8f, 1.0f })
    {
        const auto once = lynx::detectSlices (s, sens);
        const auto kept = lynx::detectSlices (s, curve, sens);
        CHECK (once == kept);
        CHECK (! kept.empty() && kept.front() == 0.0f);
        CHECK (kept.size() >= before); // (more sensitive: never fewer slices)
        before = kept.size();
    }
    CHECK (lynx::detectSlices (s, curve, 1.0f).size() > lynx::detectSlices (s, curve, 0.0f).size());
    // the cap keeps the strongest hits
    CHECK (lynx::detectSlices (s, curve, 1.0f, 5).size() == 5u);
    // onsets: detect == pick (curveOf)
    const lynx::features::Mono m { x.data(), nullptr, x.size(), rate };
    lynx::onsetdetect::Options o;
    o.sensitivity = 0.7f;
    const auto a = lynx::onsetdetect::detect (m, o);
    const auto b = lynx::onsetdetect::pick (m, lynx::onsetdetect::curveOf (m, o), o);
    CHECK (a.size() == b.size());
    for (std::size_t i = 0; i < std::min (a.size(), b.size()); ++i)
        CHECK (a[i].frame == b[i].frame && a[i].strength == b[i].strength);
    // too short: the start only
    const auto tiny = tools190zkc::sampleOf (std::vector<float> (1000, 0.1f));
    CHECK (lynx::detectSlices (tiny, lynx::sliceCurve (tiny), 0.5f) == std::vector<float> { 0.0f });
}

TEST (tools190zkc_key_alternatives_are_the_neighbours_ranked)
{
    using namespace smart190xh;
    namespace kd = lynx::keydetect;
    // the relations themselves
    const lynx::keyfollow::LoopKey c { 0, false }, a { 9, true };
    CHECK ((kd::related (c, kd::Relation::relative) == lynx::keyfollow::LoopKey { 9, true }));
    CHECK ((kd::related (a, kd::Relation::relative) == lynx::keyfollow::LoopKey { 0, false }));
    CHECK ((kd::related (c, kd::Relation::fifthUp) == lynx::keyfollow::LoopKey { 7, false }));
    CHECK ((kd::related (c, kd::Relation::fifthDown) == lynx::keyfollow::LoopKey { 5, false }));
    CHECK ((kd::related (a, kd::Relation::parallel) == lynx::keyfollow::LoopKey { 9, false }));
    CHECK (std::string (kd::relationName (kd::Relation::fifthUp)) == "fifth up");
    // a C major cadence: two alternatives, ranked by the detector's correlations, each a neighbour of the key shown
    const auto r = kd::detect (mono (cadence (0, false, 3)));
    CHECK (r.key.has_value());
    if (r.key)
    {
        const auto alts = kd::alternatives (r, *r.key);
        CHECK (alts.size() == 2u);
        if (alts.size() == 2u)
        {
            CHECK (alts[0].correlation >= alts[1].correlation);
            for (const auto& x : alts)
            {
                CHECK (x.key == kd::related (*r.key, x.relation));
                CHECK (x.closeness >= 0.0f && x.closeness <= 1.0f);
                CHECK (x.correlation <= r.correlation + 1.0e-6f);
            }
        }
        CHECK (kd::alternatives (r, *r.key, 4).size() == 4u);
    }
    // no key: none
    CHECK (kd::alternatives (kd::Result {}, c).empty());
}

TEST (tools190zkc_key_per_section_follows_a_modulation)
{
    using namespace smart190xh;
    namespace kd = lynx::keydetect;
    // 24 s in C major, then 24 s in E major (cadences): sections of 12 s name C, C, E, E
    auto first = cadence (0, false, 6);
    auto second = cadence (4, false, 6);
    first.resize ((std::size_t) (24.0 * rate), 0.0f);
    second.resize ((std::size_t) (24.0 * rate), 0.0f);
    first.insert (first.end(), second.begin(), second.end());
    const auto secs = kd::sections (mono (first), 12.0);
    CHECK (secs.size() == 4u);
    if (secs.size() == 4u)
    {
        CHECK (secs[0].key && secs[0].key->root == 0 && ! secs[0].key->minor);
        CHECK (secs[3].key && secs[3].key->root == 4 && ! secs[3].key->minor);
        CHECK (std::abs (secs[3].start - 36.0) < 1.0e-9 && std::abs (secs[3].seconds - 12.0) < 0.01);
    }
    // shorter than two sections: none
    CHECK (kd::sections (mono (std::vector<float> ((std::size_t) (15.0 * rate), 0.0f)), 12.0).empty());
}

TEST (tools190zkc_grid_phase_finds_beat_zero_off_the_start)
{
    // the panel's test loop (kick on every beat) delayed by a third of a beat: beat 0 is found there, not at the start
    lynx::SampleData loop;
    lynx::sampleanalysis::makeTestLoop (loop, 100.0, 8, 44100.0);
    const auto beat = 60.0 / 100.0;
    const auto shift = (std::size_t) std::llround (beat / 3.0 * 44100.0);
    lynx::SampleData moved;
    moved.sampleRate = 44100.0;
    moved.left.assign (shift, 0.0f);
    moved.left.insert (moved.left.end(), loop.left.begin(), loop.left.end());
    moved.right.assign (shift, 0.0f);
    moved.right.insert (moved.right.end(), loop.right.begin(), loop.right.end());
    const auto p0 = lynx::sampleanalysis::gridPhase (loop, 100.0);
    const auto p1 = lynx::sampleanalysis::gridPhase (moved, 100.0);
    CHECK (std::min (p0, beat - p0) < 0.03);
    CHECK (std::abs (p1 - beat / 3.0) < 0.03);
    CHECK (lynx::sampleanalysis::gridPhase (loop, 0.0) == 0.0);
}

TEST (tools190zkc_analyse_adds_grid_alternatives_and_keeps_the_values)
{
    lynx::SampleData loop;
    lynx::sampleanalysis::makeTestLoop (loop, 120.0, 8, 44100.0);
    const auto plain = lynx::sampleanalysis::analyseValues (loop, "groove.wav");
    const auto full = lynx::sampleanalysis::analyse (loop, "groove.wav");
    // the values are the same as before the round
    CHECK (full.valid == plain.valid);
    CHECK (full.loop.bpm == plain.loop.bpm);
    CHECK (full.loop.key == plain.loop.key);
    CHECK (full.loop.keyConfidence == plain.loop.keyConfidence);
    CHECK (full.keyUnsure == plain.keyUnsure);
    // a 16-s loop: no sections; a loop of whole beats starts on beat 0; a detected key has its neighbours
    CHECK (full.keySections.empty());
    if (full.loop.wholeBeats)
        CHECK (full.gridStart == 0.0);
    if (full.loop.key && full.loop.keySource != lynx::loopanalysis::KeySource::name)
        CHECK (full.keyAlternatives.size() == 3u);
    // a key from the name: no alternatives
    const auto named = lynx::sampleanalysis::analyse (loop, "groove A minor.wav");
    if (named.loop.keySource == lynx::loopanalysis::KeySource::name)
        CHECK (named.keyAlternatives.empty());
}

// --- the chord tool: FL's render law (REA chordtool2-spec §1, FL shot f27), drag (§5) -------------------------------------
TEST (tools190zkc_chord_render_law_is_fls)
{
    using namespace lynx;
    using namespace prchord190kd;
    // the spec's worked example: Am F C G at FL's Octave 5 (LYNX 4), held chords; C major: ref 60, A minor: ref 57
    const auto keysOf = [] (const chordstrip::Strip& s, std::size_t i) { return chordstrip::renderMain (s, s.blocks[i], 4); };
    auto c = strip ({ chord (9, { 0, 3, 7 }), chord (5, { 0, 4, 7 }), chord (0, { 0, 4, 7 }), chord (7, { 0, 4, 7 }) }, 0, false);
    CHECK (! c.lynxSmooth);
    CHECK (chordstrip::defaultRef (c, 4) == 60);
    CHECK ((keysOf (c, 0) == std::vector<int> { 60, 64, 69 }));
    CHECK ((keysOf (c, 1) == std::vector<int> { 60, 65, 69 }));
    CHECK ((keysOf (c, 2) == std::vector<int> { 60, 64, 67 }));
    CHECK ((keysOf (c, 3) == std::vector<int> { 62, 67, 71 }));
    CHECK (chordstrip::renderBass (c, c.blocks[0], 4) == 45 && chordstrip::renderBass (c, c.blocks[1], 4) == 41);
    CHECK (chordstrip::renderBass (c, c.blocks[2], 4) == 36 && chordstrip::renderBass (c, c.blocks[3], 4) == 43);
    CHECK (chordstrip::shownInversion (c, c.blocks[0], 4) == 1 && chordstrip::shownInversion (c, c.blocks[1], 4) == 2);
    CHECK (chordstrip::shownInversion (c, c.blocks[2], 4) == 0 && chordstrip::shownInversion (c, c.blocks[3], 4) == 2);
    auto a = strip ({ chord (9, { 0, 3, 7 }), chord (5, { 0, 4, 7 }), chord (0, { 0, 4, 7 }), chord (7, { 0, 4, 7 }) }, 9, true);
    CHECK (chordstrip::defaultRef (a, 4) == 57);
    CHECK ((keysOf (a, 0) == std::vector<int> { 57, 60, 64 }) && chordstrip::renderBass (a, a.blocks[0], 4) == 33);
    CHECK ((keysOf (a, 3) == std::vector<int> { 59, 62, 67 }) && chordstrip::renderBass (a, a.blocks[3], 4) == 43);
    // FL's opening shot f27 (A major, E A/E D Esus4): ⇕ 2 0 2 1, as FL drew them
    auto f = strip ({ chord (4, { 0, 4, 7 }), chord (9, { 0, 4, 7 }, 4), chord (2, { 0, 4, 7 }), chord (4, { 0, 5, 7 }) }, 9, false);
    CHECK (chordstrip::shownInversion (f, f.blocks[0], 4) == 2 && chordstrip::shownInversion (f, f.blocks[1], 4) == 0);
    CHECK (chordstrip::shownInversion (f, f.blocks[2], 4) == 2 && chordstrip::shownInversion (f, f.blocks[3], 4) == 1);
    // FL's shot f36 (C major, vi IV iii I = Am F Em C): ⇕ 1 2 0 0, as FL drew them
    auto f36 = strip ({ chord (9, { 0, 3, 7 }), chord (5, { 0, 4, 7 }), chord (4, { 0, 3, 7 }), chord (0, { 0, 4, 7 }) }, 0, false);
    CHECK (chordstrip::shownInversion (f36, f36.blocks[0], 4) == 1 && chordstrip::shownInversion (f36, f36.blocks[1], 4) == 2);
    CHECK (chordstrip::shownInversion (f36, f36.blocks[2], 4) == 0 && chordstrip::shownInversion (f36, f36.blocks[3], 4) == 0);
    // 4 notes: the 7th under the others (Cmaj7 at ref 60: B3 C E G, ⇕ 3)
    auto m7 = strip ({ chord (0, { 0, 4, 7, 11 }) });
    CHECK ((keysOf (m7, 0) == std::vector<int> { 59, 60, 64, 67 }));
    CHECK (chordstrip::shownInversion (m7, m7.blocks[0], 4) == 3);
    // the written notes follow the law (velocity 100, the block's length)
    Pattern p;
    chordstrip::WriteOptions w;
    w.octave = 4;
    CHECK (chordstrip::write (p, {}, c, w) == 16);
    CHECK (std::any_of (p.notes.begin(), p.notes.end(), [] (const Note& n) { return n.key == 45 && n.start == 0 && n.length == 4 * ppq; }));
    // Invert up / down move the window and keep the bass; a semitone renames the chord, an octave moves the window
    auto t = c;
    chordstrip::invert (t, t.blocks[2], 4, true); // C: 60 64 67 -> 64 67 72
    CHECK ((keysOf (t, 2) == std::vector<int> { 64, 67, 72 }) && chordstrip::renderBass (t, t.blocks[2], 4) == 36);
    chordstrip::invert (t, t.blocks[2], 4, false);
    CHECK ((keysOf (t, 2) == std::vector<int> { 60, 64, 67 }) && chordstrip::renderBass (t, t.blocks[2], 4) == 36);
    chordstrip::transpose (t, t.blocks[2], 1);
    CHECK (t.blocks[2].chord.root == 1 && keysOf (t, 2).front() == 61);
    chordstrip::transpose (t, t.blocks[2], 12);
    CHECK (t.blocks[2].chord.root == 1 && keysOf (t, 2).front() == 73);
    // Generate nudges unlocked windows (a step mostly), never a locked one; Smooth voicing keeps LYNX's law
    auto g = c;
    g.blocks[0].locked = true;
    chordstrip::nudgeRefs (g, 4, 7);
    CHECK (g.blocks[0].refShift == 0);
    for (const auto& b : g.blocks)
        CHECK (std::abs (b.refShift) <= 2);
    auto sm = chordstrip::fromChords ({ chord (0, { 0, 4, 7 }), chord (5, { 0, 4, 7 }) }, 0, false, 4 * ppq, 4, true);
    CHECK (sm.lynxSmooth && (chordstrip::renderMain (sm, sm.blocks[1], 4) == std::vector<int> { 60, 65, 69 }));
    // learn: the lowest played main key becomes the window
    const auto learned = chordstrip::learnBlock (c, c.blocks[0], { 64, 67, 72 }, 4);
    CHECK (learned && (chordstrip::renderMain (c, *learned, 4) == std::vector<int> { 64, 67, 72 }));
}

TEST (tools190zkc_chord_drag_slide_swap_resize)
{
    using namespace lynx;
    using namespace prchord190kd;
    const auto bar = 4 * ppq;
    const auto starts = [] (const chordstrip::Strip& s) {
        std::vector<std::int64_t> out;
        for (std::size_t i = 0; i < s.blocks.size(); ++i)
            out.push_back (s.startOf (i));
        return out;
    };
    auto s = strip ({ chord (0, { 0, 4, 7 }), chord (5, { 0, 4, 7 }), chord (7, { 0, 4, 7 }) });
    // slide right by a beat: the blocks in the way are pushed edge to edge, a gap opens before the moved one
    auto a = s;
    CHECK (chordstrip::moveBlock (a, 1, bar + ppq, chordstrip::Nudge::slide) == 1);
    CHECK ((starts (a) == std::vector<std::int64_t> { 0, bar + ppq, 2 * bar + ppq }));
    CHECK (a.blocks[1].gap == ppq && a.length() == 3 * bar + ppq);
    CHECK (chordstrip::blockAt (a, bar) == -1 && chordstrip::blockAt (a, bar + ppq) == 1);
    // slide left past the start: stops where the blocks before it fit
    auto b = a;
    chordstrip::moveBlock (b, 2, -5 * bar, chordstrip::Nudge::slide);
    CHECK ((starts (b) == std::vector<std::int64_t> { 0, bar, 2 * bar }));
    // swap: past the middle of the next block the two change places (the chords move, the grid stays)
    auto c = s;
    CHECK (chordstrip::moveBlock (c, 0, bar / 2 + 1, chordstrip::Nudge::swap) == 1);
    CHECK (c.blocks[0].chord.root == 5 && c.blocks[1].chord.root == 0 && (starts (c) == std::vector<std::int64_t> { 0, bar, 2 * bar }));
    // not past the middle: it stays against its neighbour (no gap to move into)
    auto d = s;
    CHECK (chordstrip::moveBlock (d, 0, bar / 2 - 1, chordstrip::Nudge::swap) == 0);
    CHECK (d == s);
    // resize the end: a touching neighbour follows; at least a sixth of a beat (or the snap)
    auto e = s;
    chordstrip::resizeBlock (e, 0, bar - ppq, true, ppq);
    CHECK (e.blocks[0].length == bar - ppq && e.blocks[1].length == bar + ppq && e.startOf (1) == bar - ppq && e.length() == 3 * bar);
    chordstrip::resizeBlock (e, 0, 0, true, ppq);
    CHECK (e.blocks[0].length == ppq);
    // the snap steps (FL's list)
    CHECK (chordstrip::snapTicks (0) == 1 && chordstrip::snapTicks (2) == ppq / 4 && chordstrip::snapTicks (5) == ppq);
    // written notes follow the gaps
    Pattern p;
    chordstrip::WriteOptions w;
    chordstrip::write (p, {}, a, w);
    CHECK (std::none_of (p.notes.begin(), p.notes.end(), [&] (const Note& n) { return n.start >= bar && n.start < bar + ppq; }));
}

// --- FL's Slice stretch / Slice map (REA slicestretch-spec), revision 22 ----------------------------------------------------
TEST (tools190zkc_slice_map_and_slice_stretch)
{
    using namespace smart190xh;
    namespace ss = lynx::slicestretch;
    // 8 hits a quarter second apart after 50 ms of silence
    std::vector<float> x ((std::size_t) (rate * 2.2), 0.0f);
    for (int i = 0; i < 8; ++i)
        addHit (x, 0.05 + 0.25 * i, 0.6f, (unsigned) i + 21);
    const auto s = tools190zkc::sampleOf (x);
    // FL's detector finds each hit (at its attack, within a few ms), 60 ms apart at least
    const auto on = ss::detectOnsets (s);
    CHECK (on.size() == 8u);
    for (std::size_t i = 0; i < std::min<std::size_t> (on.size(), 8); ++i)
        CHECK (std::abs ((double) on[i] / rate - (0.05 + 0.25 * (double) i)) < 0.006);
    // markers win when there are 2 or more
    auto marked = s;
    marked.markerStarts = { 0, (std::int64_t) (rate * 1.0) };
    CHECK ((ss::slicesOf (marked) == std::vector<std::int64_t> { 0, (std::int64_t) (rate * 1.0) }));
    // Slice map at 2x: each hit lands at twice its time, unstretched, silence between (and before the first)
    const auto map = ss::render (s, 2.0, 4);
    CHECK (map != nullptr && map->frames() == (std::size_t) std::llround (x.size() * 2.0));
    if (map != nullptr && on.size() == 8u)
    {
        const auto at = (std::size_t) (on[3] * 2);
        double same = 0.0;
        for (std::size_t k = 0; k < 400; ++k)
            same = std::max (same, (double) std::abs (map->left[at + k] - x[(std::size_t) on[3] + k]));
        CHECK (same < 1.0e-6); // (the hit's head unchanged)
        double gapPeak = 0.0;
        for (auto k = (std::size_t) (on[3] + on[4] + 0.02 * rate); k < (std::size_t) (on[4] * 2) - 10; ++k)
            gapPeak = std::max (gapPeak, (double) std::abs (map->left[k]));
        CHECK (gapPeak < 1.0e-4); // (the slot after a short slice stays silent)
        double head = 0.0;
        for (std::size_t k = 0; k < (std::size_t) (on[0] * 2); ++k)
            head = std::max (head, (double) std::abs (map->left[k]));
        CHECK (head == 0.0);
    }
    // Slice stretch: the length is FL's, every hit starts where Slice map puts it
    const auto st = ss::render (s, 1.5, 3, [] (const lynx::SampleData& in, std::int64_t to) {
        auto out = std::make_shared<lynx::SampleData>(); // (a plain resample stands in for the stretcher here)
        out->sampleRate = in.sampleRate;
        out->left.resize ((std::size_t) to);
        for (std::int64_t i = 0; i < to; ++i)
            out->left[(std::size_t) i] = in.left[(std::size_t) std::min<std::int64_t> ((std::int64_t) in.left.size() - 1, i * (std::int64_t) in.left.size() / to)];
        return out;
    });
    CHECK (st != nullptr && st->frames() == (std::size_t) std::llround (x.size() * 1.5));
    // ratio 1: still sliced and declicked (FL never skips these modes), the rest the same
    const auto one = ss::render (s, 1.0, 4);
    CHECK (one != nullptr && one->frames() == x.size());
    // the declick tail: the last sample of a slice is silent
    std::vector<float> tone (2000, 0.5f);
    ss::declickTail (tone.data(), (std::int64_t) tone.size(), rate);
    CHECK (tone.back() == 0.0f && tone.front() == 0.5f);
    // other modes: nothing
    CHECK (ss::render (s, 2.0, 1) == nullptr);
}

TEST (tools190zkc_slice_modes_only_from_revision_22)
{
    lynx::SamplerSettings sampler;
    sampler.stretchMethod = lynx::StretchMethod::transients;
    for (const int mode : { 3, 4 })
    {
        sampler.flStretchMode = mode;
        // an older channel (revision 20): exactly the options (and so the render and its cache key) it had before
        const auto old = lynx::stretchOptionsOf (sampler, 20);
        CHECK (old == lynx::stretchOptionsOf (sampler) && old.flSliceMode == 0);
        CHECK (lynx::stretchOptionsKey (old, sampler.stretchMethod) == lynx::stretchOptionsKey (lynx::stretchOptionsOf (sampler), sampler.stretchMethod));
        // revision 22: FL's slice law, with its own cache key
        const auto now = lynx::stretchOptionsOf (sampler, 22);
        CHECK (now.flSliceMode == mode);
        CHECK (lynx::stretchOptionsKey (now, sampler.stretchMethod) != lynx::stretchOptionsKey (old, sampler.stretchMethod));
    }
    sampler.flStretchMode = 5; // (Auto stays as it was)
    CHECK (lynx::stretchOptionsOf (sampler, 22).flSliceMode == 0);
    CHECK (lynx::ChannelDef {}.engineRev == 32); // (round 191k-A: 32; round 191g: 28; round 190zz-B: 27; round 190zv: 24; round 190zq-A2: 23)
    // an old channel's stretch renders bit-identical to the stretch without the options' new field
    std::vector<float> x (44100, 0.0f);
    for (int i = 0; i < 4; ++i)
        smart190xh::addHit (x, 0.1 + 0.2 * i, 0.5f, (unsigned) i + 5);
    const auto s = tools190zkc::sampleOf (x);
    sampler.flStretchMode = 3;
    const auto a = lynx::timeStretch (s, 1.3, sampler.stretchMethod, 0.0, lynx::stretchOptionsOf (sampler, 20));
    const auto b = lynx::timeStretch (s, 1.3, sampler.stretchMethod, 0.0, lynx::stretchOptionsOf (sampler));
    CHECK (a != nullptr && b != nullptr && a->left == b->left);
}

// --- Fruity Slicer 2 import (REA slicer2-spec) --------------------------------------------------------------------------------
namespace tools190zkc
{
// a Fruity Slicer 2 0xD5 payload as FL 2026 writes it (version 4, one track), LYNX's own bytes from the spec's layout
inline std::vector<std::uint8_t> slicer2State (const std::string& path, int root, const std::vector<std::array<int, 3>>& slices /* key, start, end */,
                                               std::uint8_t reverseOn = 255, bool embed = false)
{
    std::vector<std::uint8_t> d;
    const auto put = [&d] (const void* p, std::size_t n) { d.insert (d.end(), (const std::uint8_t*) p, (const std::uint8_t*) p + n); };
    const auto i32 = [&put] (std::int32_t v) { put (&v, 4); };
    const auto f32 = [&put] (float v) { put (&v, 4); };
    const auto str = [&] (const std::string& t) { i32 ((std::int32_t) t.size() + 1); put (t.c_str(), t.size() + 1); };
    std::vector<std::uint8_t> body;
    std::swap (d, body);
    i32 (1); i32 (8); i32 (0); put ("slc1", 4);
    i32 (4); i32 (1); i32 (embed ? 1 : 0); i32 (1); i32 (16); f32 (0.75f); d.push_back (0); f32 (0.5f); i32 (root);
    i32 (0); f32 (0.7694f); f32 (0.5f); i32 (2); f32 (0.75f); i32 (0); d.push_back (0); i32 (0); f32 (1.0f); f32 (0.0f); i32 (0);
    i32 (0); str (path); i32 ((std::int32_t) slices.size()); f32 (98.0f); i32 (-1); f32 (1.0f);
    i32 (embed ? 1 : 0);
    if (embed)
    {
        i32 (4); i32 (1); i32 (44100);
        for (int k = 0; k < 4; ++k)
            f32 (0.25f * (float) k);
    }
    for (std::size_t i = 0; i < slices.size(); ++i)
    {
        i32 (-1); i32 (slices[i][0]); i32 (slices[i][1]); i32 (slices[i][2]); f32 (0.7694f); f32 (0.5f); i32 (0); f32 (0.5f);
        d.push_back ((std::uint8_t) (i == reverseOn ? 4 : 0)); f32 (0.0f); i32 (0);
        for (const auto v : { 1.0f, 0.0f, 0.0f, 0.0f, 0.5f, 1.0f, 0.1f })
            f32 (v);
        str (std::to_string (i + 1));
    }
    i32 (0);
    auto plugin = d;
    d.clear();
    std::uint32_t one = 1;
    put (&one, 4); put (&one, 4);
    std::uint64_t n = 12 + plugin.size();
    put (&n, 8);
    std::uint32_t zero = 0;
    put (&zero, 4);
    std::uint64_t m = plugin.size();
    put (&m, 8);
    d.insert (d.end(), plugin.begin(), plugin.end());
    std::uint32_t two = 2, size = 56;
    put (&two, 4); put (&size, 4);
    d.resize (d.size() + 56, 0);
    return d;
}
} // namespace tools190zkc

TEST (tools190zkc_fruity_slicer_2_import)
{
    namespace s2 = lynx::fslicer2;
    const auto bytes = tools190zkc::slicer2State ("C:\\Loops\\break.wav", 48, { { { -1, 0, 1000 } }, { { -1, 1000, 2500 } }, { { 70, 2500, 4000 } } }, 1);
    const auto st = s2::parse (bytes);
    CHECK (st.has_value());
    if (! st)
        return;
    CHECK (st->version == 4 && st->rootNote == 48 && st->path == "C:\\Loops\\break.wav" && st->slices.size() == 3u);
    CHECK (st->semitones == 2 && std::abs (st->sampleBpm - 98.0f) < 1.0e-6f);
    // keys: the root + index, else the slice's own
    CHECK (s2::sliceKey (*st, 0) == 48 && s2::sliceKey (*st, 1) == 49 && s2::sliceKey (*st, 2) == 70);
    const auto fs = s2::toFruitySlicer (*st, "/x/break.wav", 4000, 44100);
    CHECK (fs.slices.size() == 3u && fs.slices[1].position == 1000 && fs.slices[2].key == 70 && fs.slices[0].key == 48);
    CHECK (fs.slices[1].reversed() && ! fs.slices[0].reversed());
    CHECK (fs.pitchCents == 250); // (2 semitones + 0.75 cents knob = +50 cents)
    CHECK (std::abs (fs.bpm - 98.0f) < 1.0e-6f);
    // LYNX's Fruity Slicer plays it: its key table has the three slices on their keys
    const auto table = lynx::fslicer::keyTable (fs);
    CHECK (table.size() > 70u && table[48] == 0 && table[49] == 1 && table[70] == 2 && table[50] == -1);
    // the import: the channel becomes Fruity Slicer on the found file; nothing approximated in this plain state
    lynx::ChannelDef def;
    def.name = "Slicer 2";
    std::vector<std::string> notes;
    CHECK (s2::importChannel (def, bytes, [] (const std::string&) { return std::string ("/x/break.wav"); }, {}, {}, &notes));
    CHECK (def.instrument == lynx::InstrumentKind::fruityslicer && def.samplePath == "/x/break.wav" && lynx::fslicer::parse (def.pluginState).has_value());
    CHECK (notes.empty());
    // not found: the channel is left alone
    lynx::ChannelDef other;
    CHECK (! s2::importChannel (other, bytes, [] (const std::string&) { return std::string(); }, {}, {}, nullptr));
    // embedded audio becomes a WAV the project keeps
    const auto emb = tools190zkc::slicer2State ("", 60, { { { -1, 0, 4 } } }, 255, true);
    const auto es = s2::parse (emb);
    CHECK (es && es->embedded.size() == 1u && es->embedded[0].size() == 4u && es->embeddedRate == 44100);
    if (es)
    {
        const auto wav = s2::embeddedWav (*es);
        CHECK (wav.size() == 44u + 16u && wav[0] == 'R' && wav[8] == 'W');
    }
    lynx::ChannelDef third;
    std::vector<std::uint8_t> saved;
    CHECK (s2::importChannel (third, emb, {}, [&saved] (const std::vector<std::uint8_t>& w, const std::string&) { saved = w; return std::string ("/x/embedded.wav"); }));
    CHECK (third.samplePath == "/x/embedded.wav" && saved.size() == 60u);
    // a differing slice end and a per-slice gain are reported
    auto odd = *st;
    odd.slices[0].end = 900;
    odd.slices[2].gain = 0.5f;
    const auto ap = s2::approximations (odd);
    CHECK (std::find (ap.begin(), ap.end(), "slice ends") != ap.end() && std::find (ap.begin(), ap.end(), "per-slice gain / pan") != ap.end());
    // FL's own preset (no sample): read, nothing to import
    CHECK (! s2::parse ({ 1, 2, 3 }).has_value());
}

TEST (tools190zkc_chord_advanced_knobs)
{
    using namespace lynx;
    using namespace prchord190kd;
    // the defaults are the generator as it was (FL's knobs at their middle)
    CHECK (std::abs (chordstrip::Advanced {}.repeatFactor() - 0.15f) < 1.0e-7f && chordstrip::Advanced {}.extensionScale() == 1.0f);
    const auto base = strip ({ chord (0, { 0, 4, 7 }), chord (7, { 0, 4, 7 }), chord (9, { 0, 3, 7 }), chord (5, { 0, 4, 7 }),
                               chord (0, { 0, 4, 7 }), chord (7, { 0, 4, 7 }), chord (9, { 0, 3, 7 }), chord (5, { 0, 4, 7 }) });
    // Looping bias 1, 2 blocks per loop: every block repeats the one two before
    auto a = base;
    chordstrip::GenerateOptions o;
    o.seed = 11;
    o.advanced.loopBias = 1.0f;
    o.advanced.loopLength = 2;
    chordstrip::generate (a, {}, o);
    for (std::size_t i = 2; i < a.blocks.size(); ++i)
        CHECK (a.blocks[i].chord == a.blocks[i - 2].chord);
    // Chord repeats high: neighbours repeat more often than at the default, over many seeds
    int low = 0, high = 0;
    for (std::uint32_t seed = 1; seed <= 60; ++seed)
    {
        auto x = base, y = base;
        chordstrip::GenerateOptions p;
        p.seed = seed;
        chordstrip::generate (x, {}, p);
        p.advanced.repeats = 1.0f;
        chordstrip::generate (y, {}, p);
        for (std::size_t i = 1; i < x.blocks.size(); ++i)
        {
            low += x.blocks[i].chord == x.blocks[i - 1].chord ? 1 : 0;
            high += y.blocks[i].chord == y.blocks[i - 1].chord ? 1 : 0;
        }
    }
    CHECK (high > low);
    // Max per chord 1: no ninths even at Adventurous 1; Frequency 0: triads only
    for (std::uint32_t seed = 1; seed <= 30; ++seed)
    {
        auto z = base;
        chordstrip::GenerateOptions p;
        p.seed = seed;
        p.adventure = 1.0f;
        p.advanced.maxExtensions = 1;
        chordstrip::generate (z, {}, p);
        for (const auto& b : z.blocks)
            CHECK (std::find (b.chord.intervals.begin(), b.chord.intervals.end(), 14) == b.chord.intervals.end());
        p.advanced.extensions = 0.0f;
        chordstrip::generate (z, {}, p);
        for (const auto& b : z.blocks)
            CHECK (b.chord.intervals.size() == 3u);
    }
}

TEST (tools190zkc_fruity_slicer_2_in_an_flp)
{
    using namespace lynx;
    // an .flp channel holding Fruity Slicer 2 (FL's plugin name and its state): the import plays it on LYNX's Fruity
    // Slicer and the report lists it as approximated (before round 190zk-C: a silent stand-in)
    Song song = Song::makeDefault();
    ChannelDef slicer;
    slicer.name = "Break";
    slicer.instrument = InstrumentKind::fruityslicer;
    slicer.samplePath = "C:\\loops\\break.wav";
    slicer.pluginState = fslicer::write (fslicer::fresh ("C:\\loops\\break.wav", 44100));
    song.channels.push_back (slicer);
    const auto index = song.channels.size() - 1;
    flpexport::Options options;
    flpexport::Report exportReport;
    auto project = flp::parseProject (flpexport::exportFlp (song, options, exportReport));
    CHECK (index < project.channels.size());
    if (index >= project.channels.size())
        return;
    auto odd = tools190zkc::slicer2State ("C:\\loops\\break.wav", 60, { { { -1, 0, 1000 } }, { { -1, 1000, 2000 } } });
    project.channels[index].pluginName = "Fruity Slicer 2";
    project.channels[index].pluginState = odd;
    FlpImportOptions importOptions;
    importOptions.fileExists = [] (const std::string&) { return true; };
    FlpImportReport report;
    importOptions.report = &report;
    const auto back = importFlp (project, importOptions);
    CHECK (index < back.channels.size() && back.channels[index].instrument == InstrumentKind::fruityslicer);
    if (index < back.channels.size())
    {
        const auto st = fslicer::parse (back.channels[index].pluginState);
        CHECK (st && st->slices.size() == 2u && st->slices[1].position == 1000 && st->slices[1].key == 61);
    }
    bool listed = false;
    for (const auto& [what, n] : report.approximated)
        listed = listed || what.find ("Fruity Slicer 2") != std::string::npos;
    CHECK (listed);
}
