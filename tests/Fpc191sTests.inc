// Round 191s (issue #472's rest): FPC's envelope editor with several points at once (FL's Points selection: Delete, Cut,
// Copy, Paste (insert), Paste (replace), Duplicate; a group drag), Type in value and the Tools / State entries of its ▾
// Options menu (core/FpcEnvelopeEdit.h).

#include "core/FpcEnvelopeEdit.h"

namespace
{
// 0 → 1 → 0.5 → 0.25 → 0, one unit apart; decay on point 1, sustain on point 2
lynx::fpc::Envelope env191s()
{
    lynx::fpc::Envelope e;
    e.points = { { 0.0, 0.0, 0.0f, 0 }, { 1.0, 1.0, 0.0f, 0 }, { 1.0, 0.5, 0.0f, 0 }, { 1.0, 0.25, 0.0f, 0 }, { 1.0, 0.0, 0.0f, 0 } };
    e.tail[2] = 1; // decay
    e.tail[4] = 2; // sustain
    return e;
}
std::vector<double> starts191s (const lynx::fpc::Envelope& e)
{
    std::vector<double> t;
    for (int i = 0; i < (int) e.points.size(); ++i)
        t.push_back (lynx::fpcenv::startOf (e, i));
    return t;
}
bool near191s (const std::vector<double>& a, const std::vector<double>& b)
{
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (std::abs (a[i] - b[i]) > 1.0e-9)
            return false;
    return true;
}
} // namespace

TEST (fpc191s_points_selection)
{
    using namespace lynx;
    namespace E = fpcenv;
    {
        auto e = env191s();
        E::deletePoints (e, { 2, 0, 99 }); // (the first stays; an index out of range is ignored)
        CHECK (near191s (starts191s (e), { 0, 1, 3, 4 }));
        CHECK (E::marker (e, E::decayPoint) == 1 && E::marker (e, E::sustainPoint) == -1);
    }
    {
        auto e = env191s();
        // the later points close the gap: the point after the cut one lands on the time of the point before it (FL, Gross
        // Beat's capture 190mk A1.4: P3 onto P0's time)
        E::cutPoints (e, { 2 });
        CHECK (near191s (starts191s (e), { 0, 1, 1, 2 }));
        CHECK (e.points[2].value == 0.25);
    }
    const auto clip = E::copyPoints (env191s(), { 2, 1 });
    CHECK (clip.points.size() == 2 && clip.points[0].time == 0.0 && clip.length() == 1.0 && clip.points[0].value == 1.0);
    {
        auto e = env191s();
        const auto picked = E::pasteInsert (e, { 1, 2 }, clip, 0.0); // after the selection, the later points move on
        CHECK (near191s (starts191s (e), { 0, 1, 2, 2, 3, 4, 5 }));
        CHECK ((picked == std::vector<int> { 3, 4 }) && e.points[3].value == 1.0 && e.points[4].value == 0.5);
        CHECK (E::marker (e, E::decayPoint) == 1 && E::marker (e, E::sustainPoint) == 2);
        auto d = env191s();
        CHECK (E::duplicatePoints (d, { 1, 2 }) == picked && d == e);
    }
    {
        auto e = env191s();
        const auto picked = E::pasteInsert (e, {}, clip, 2.5); // nothing selected: at the time given
        CHECK (near191s (starts191s (e), { 0, 1, 2, 2.5, 3.5, 4, 5 }));
        CHECK ((picked == std::vector<int> { 3, 4 }));
    }
    {
        auto e = env191s();
        const auto picked = E::pasteReplace (e, { 3 }, clip); // the selection goes, the copy starts where it started
        CHECK (near191s (starts191s (e), { 0, 1, 2, 3, 4, 5 }));
        CHECK ((picked == std::vector<int> { 3, 4 }) && e.points[3].value == 1.0 && e.points[5].value == 0.0);
        auto none = env191s();
        CHECK (E::pasteReplace (none, {}, clip).empty() && none == env191s());
    }
}

TEST (fpc191s_group_drag_and_levels)
{
    using namespace lynx;
    namespace E = fpcenv;
    const auto original = env191s();
    auto e = original;
    E::moveGroup (e, original, { 1, 2 }, 0.5, -0.2, false); // slide off: the others keep their times
    CHECK (near191s (starts191s (e), { 0, 1.5, 2.5, 3, 4 }));
    CHECK (std::abs (e.points[1].value - 0.8) < 1e-12 && std::abs (e.points[2].value - 0.3) < 1e-12 && e.points[3].value == 0.25);
    E::moveGroup (e, original, { 1, 2 }, 0.0, 0.3, false); // the highest stays ≤ 1: the shape is kept
    CHECK (e.points[1].value == 1.0 && e.points[2].value == 0.5);
    E::moveGroup (e, original, { 1, 2 }, 5.0, 0.0, false); // held by the point after the group
    CHECK (near191s (starts191s (e), { 0, 2, 3, 3, 4 }));
    E::moveGroup (e, original, { 1, 2 }, -5.0, 0.0, false); // and by the one before it
    CHECK (near191s (starts191s (e), { 0, 0, 1, 3, 4 }));
    E::moveGroup (e, original, { 1, 2 }, 5.0, 0.0, true); // slide on: the later points move with the group
    CHECK (near191s (starts191s (e), { 0, 6, 7, 8, 9 }));
    E::moveGroup (e, original, { 0, 2 }, 1.0, 0.0, false); // the first point keeps time 0
    CHECK (near191s (starts191s (e), { 0, 1, 3, 3, 4 }));
    CHECK (E::marker (e, E::decayPoint) == 1 && E::marker (e, E::sustainPoint) == 2); // (the markers follow their points)

    auto v = original;
    E::setLevels (v, { 1, 3 }, 1.7);
    CHECK (v.points[1].value == 1.0 && v.points[3].value == 1.0 && v.points[2].value == 0.5);
    for (int i = 0; i < 5; ++i)
        CHECK (std::abs (E::levelAt (original, E::startOf (original, i)) - original.points[(std::size_t) i].value) < 1e-9);
}

TEST (fpc191s_tools_and_state)
{
    using namespace lynx;
    namespace E = fpcenv;
    auto e = env191s();
    e.points[2].tension = 0.4f;
    E::flipLevels (e);
    CHECK (e.points[1].value == 0.0 && e.points[0].value == 1.0 && e.points[2].tension == -0.4f);
    auto n = env191s();
    for (auto& p : n.points)
        p.value = 0.25 + p.value * 0.5;
    E::normalizeLevels (n);
    CHECK (n.points[0].value == 0.0 && n.points[1].value == 1.0 && std::abs (n.points[2].value - 0.5) < 1e-12);
    E::makePointsSmooth (n);
    for (int i = 0; i < (int) n.points.size(); ++i)
        CHECK (E::mode (n, i) == 10);

    // Copy / Paste state
    auto target = E::defaultEnvelope (0);
    E::pasteState (target, env191s());
    CHECK (target.points == env191s().points && E::marker (target, E::sustainPoint) == 2);

    // Analyze audio file: the levels over the span, the first at 0, the last at the span's end
    std::vector<float> peaks;
    for (int k = 0; k < 256; ++k)
        peaks.push_back (k < 128 ? (float) k / 128.0f : 1.0f - (float) (k - 128) / 128.0f);
    auto a = env191s();
    E::fromLevels (a, peaks, 3.0);
    CHECK (a.points.size() >= 3 && a.points[0].time == 0.0 && std::abs (E::length (a) - 3.0) < 1e-9);
    CHECK (E::marker (a, E::decayPoint) == -1 && E::marker (a, E::sustainPoint) == -1);
}

// State › Presets / Open / Save state file and Tools › Make all loop, byte for byte against FL 2026 (capture 191s: FPC's
// "Short burst" preset, FL's own save of it, and FL's save after Make all loop)
TEST (fpc191s_state_file_and_make_all_loop)
{
    namespace E = lynx::fpcenv;
    const auto bytes = [] (std::initializer_list<int> v) {
        std::vector<std::uint8_t> out;
        for (const auto b : v)
            out.push_back ((std::uint8_t) b);
        return out;
    };
    // FL's Plugins\Fruity\Generators\FPC\Data\Envelopes\Short burst.fnv (version 0: floats, no types)
    const auto preset = bytes ({ 0x01,0,0,0, 0,0,0,0, 0x02,0,0,0, 0,0,0,0, 0,0,0x80,0x3f, 0,0,0,0, 0xcd,0xcc,0xcc,0x3e, 0,0,0,0,
                                 0x28,0x5c,0x8f,0x3e, 0,0,0,0, 0xff,0xff,0xff,0xff, 0xff,0xff,0xff,0xff, 0xff,0xff,0xff,0xff,
                                 0xff,0xff,0xff,0xff, 0x80,0,0,0, 0x80,0,0,0, 0,0,0,0, 0x80,0,0,0 });
    // FL's Save state file... right after loading it (version 3)
    const auto flSaved = bytes ({ 0x01,0,0,0, 0x03,0,0,0, 0x02,0,0,0, 0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0xf0,0x3f, 0,0,0,0, 0,0,0,0,
                                  0,0,0,0xa0,0x99,0x99,0xd9,0x3f, 0,0,0,0,0,0,0,0, 0x28,0x5c,0x8f,0x3e, 0,0,0,0x01,
                                  0,0,0,0, 0xff,0xff,0xff,0xff, 0xff,0xff,0xff,0xff, 0xff,0xff,0xff,0xff, 0xff,0xff,0xff,0xff,
                                  0x80,0,0,0, 0x80,0,0,0, 0,0,0,0, 0x80,0,0,0 });
    // FL's save after Tools › Make all loop
    const auto flLooped = bytes ({ 0x01,0,0,0, 0x03,0,0,0, 0x03,0,0,0, 0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0xf0,0x3f, 0,0,0,0, 0,0,0,0,
                                   0,0,0,0xa0,0x99,0x99,0xd9,0x3f, 0,0,0,0,0,0,0,0, 0x28,0x5c,0x8f,0x3e, 0,0,0,0x01,
                                   0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0xf0,0x3f, 0,0,0,0, 0x02,0,0,0,
                                   0,0,0,0, 0xff,0xff,0xff,0xff, 0xff,0xff,0xff,0xff, 0,0,0,0, 0x02,0,0,0,
                                   0x80,0,0,0, 0x80,0,0,0, 0,0,0,0, 0x80,0,0,0 });
    const auto base = E::defaultEnvelope (0);
    const auto loaded = E::readStateFile (preset.data(), preset.size(), base);
    CHECK (loaded.has_value());
    if (! loaded)
        return;
    CHECK (loaded->index == base.index && loaded->points.size() == 2 && E::enabled (*loaded));
    CHECK (E::writeStateFile (*loaded) == flSaved);
    // FL's own version-3 file reads back to the same envelope
    const auto again = E::readStateFile (flSaved.data(), flSaved.size(), base);
    CHECK (again.has_value() && again->points == loaded->points && again->tail == loaded->tail);
    auto looped = *loaded;
    E::makeAllLoop (looped);
    CHECK (E::writeStateFile (looped) == flLooped);
    CHECK (E::marker (looped, E::loopStart) == 0 && E::marker (looped, E::sustainPoint) == 2 && E::marker (looped, E::decayPoint) == -1);
    // not such a stream: Gross Beat's kind 3, a cut file
    auto other = flSaved;
    other[0] = 3;
    CHECK (! E::readStateFile (other.data(), other.size(), base));
    CHECK (! E::readStateFile (flSaved.data(), flSaved.size() - 1, base));
}
