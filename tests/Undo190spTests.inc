// Round 190sp (0.1.33 perf block E, QUEUE item 13): the undo history shares the song's big containers (core/CowVector.h)

#include "core/CowVector.h"
#include "core/SongBytes.h"

#include <deque>
#include <random>

TEST (undo190sp_cowvector_copies_and_shares)
{
    using namespace lynx;
    CowVector<int> a { 1, 2, 3 };
    auto deep = a; // (no scope: a copy of its own, as std::vector)
    CHECK (! deep.sharesWith (a) && deep == a);
    CowVector<int> shared;
    {
        const ShareCopies scope;
        shared = a;
    }
    CHECK (shared.sharesWith (a) && a.isShared());
    a[0] = 9; // (the first change copies the buffer for `a`)
    CHECK (! shared.sharesWith (a) && shared.vec() == std::vector<int> ({ 1, 2, 3 }) && a.vec() == std::vector<int> ({ 9, 2, 3 }));
    CHECK (! a.isShared() && ! shared.isShared());
    // reading never copies, also through a non-const vector's const view
    {
        const ShareCopies scope;
        shared = a;
    }
    const auto& view = std::as_const (a);
    CHECK (view.size() == 3 && view[1] == 2 && view.front() == 9 && view.back() == 3 && a.sharesWith (shared));
    const std::vector<int>& asVector = a; // (the conversion to const std::vector& reads)
    CHECK (asVector.size() == 3 && a.sharesWith (shared));
    // erase / insert with an iterator of the shared buffer: the position is the same in the copy
    const auto it = std::as_const (a).begin() + 1;
    a.erase (it);
    CHECK (a.vec() == std::vector<int> ({ 9, 3 }) && shared.vec() == std::vector<int> ({ 9, 2, 3 }));
    {
        const ShareCopies scope;
        shared = a;
    }
    a.insert (std::as_const (a).begin() + 1, 5);
    CHECK (a.vec() == std::vector<int> ({ 9, 5, 3 }) && shared.vec() == std::vector<int> ({ 9, 3 }));
    // clear / assign of a shared buffer leave the other side alone
    {
        const ShareCopies scope;
        shared = a;
    }
    a.clear();
    CHECK (a.empty() && shared.size() == 3);
    a = std::vector<int> { 4 };
    CHECK (a.size() == 1 && shared.size() == 3);
    // edit() for functions that take a std::vector&
    {
        const ShareCopies scope;
        shared = a;
    }
    a.edit().push_back (6);
    CHECK (a.vec() == std::vector<int> ({ 4, 6 }) && shared.vec() == std::vector<int> ({ 4 }));
    // an empty vector holds nothing and shares nothing
    CowVector<int> none;
    CHECK (none.empty() && none.data() == nullptr && none.identity() == nullptr && none.begin() == none.end());
}

namespace undo190sp
{
using namespace lynx;

// A song with the containers the history shares: patterns with notes (some with MPE curves), a Patcher graph on a
// channel and on a mixer slot, a playlist
inline Song sampleSong()
{
    auto s = Song::makeDefault();
    s.patterns.resize (6);
    for (std::size_t p = 0; p < s.patterns.size(); ++p)
    {
        s.patterns[p].name = "Pattern " + std::to_string (p + 1);
        for (int k = 0; k < 40; ++k)
        {
            Note n;
            n.start = k * ticksPerStep;
            n.key = 48 + (int) ((k * 7 + p) % 24);
            n.velocity = 0.5f + 0.01f * (float) k;
            if (k % 13 == 0)
                n.curves.edit().lane (NoteCurveLane::pitch) = { { 0, 0.0f }, { 96, 0.25f } };
            s.patterns[p].notes.push_back (n);
        }
    }
    s.channels[0].patcher.nodes.resize (4);
    for (std::size_t i = 0; i < 4; ++i)
        s.channels[0].patcher.nodes[i].x = 10.0f * (float) i;
    if (s.mixer.size() < 2)
        s.mixer.resize (2);
    s.mixer[1].effects.resize (1);
    s.mixer[1].effects[0].kind = EffectKind::patcher;
    s.mixer[1].effects[0].patcher.nodes.resize (3);
    for (int c = 0; c < 30; ++c)
    {
        Clip clip;
        clip.pattern = c % 6;
        clip.track = c % 5;
        clip.start = c * 4 * ppq;
        clip.length = 4 * ppq;
        s.playlist.push_back (clip);
    }
    return s;
}

// what the edits below change (Song has no operator==): every pattern, channel, mixer track and clip
inline bool same (const Song& a, const Song& b)
{
    return a.patterns == b.patterns && a.channels == b.channels && a.mixer == b.mixer && a.playlist == b.playlist && a.bpm == b.bpm;
}

// One random edit of the kinds a project gets: a note moved / added / deleted, a clip moved, a Patcher node moved, a
// pattern added / renamed, a level changed
inline void randomEdit (Song& s, std::mt19937& rng)
{
    const auto pick = [&rng] (std::size_t n) { return n == 0 ? 0 : (std::size_t) (rng() % n); };
    switch (rng() % 9)
    {
        case 0: { auto& p = s.patterns[pick (s.patterns.size())]; if (! p.notes.empty()) p.notes[pick (p.notes.size())].key += 1; break; }
        case 1: { auto& p = s.patterns[pick (s.patterns.size())]; Note n; n.start = (std::int64_t) (rng() % 2000); p.notes.push_back (n); break; }
        case 2: { auto& p = s.patterns[pick (s.patterns.size())]; if (! p.notes.empty()) p.notes.erase (std::as_const (p.notes).begin() + (std::ptrdiff_t) pick (p.notes.size())); break; }
        case 3: { if (! s.playlist.empty()) s.playlist[pick (s.playlist.size())].start += ppq; break; }
        case 4: { auto& nodes = s.channels[0].patcher.nodes; if (! nodes.empty()) nodes[pick (nodes.size())].y += 1.0f; break; }
        case 5: { s.patterns.push_back ({}); s.patterns.back().name = "New " + std::to_string (rng() % 100); break; }
        case 6: { s.patterns[pick (s.patterns.size())].name += "*"; break; }
        case 7: { s.channels[0].volume = (float) (rng() % 100) / 100.0f; break; }
        default: { auto& p = s.patterns[pick (s.patterns.size())]; if (! p.notes.empty()) p.notes[pick (p.notes.size())].curves.edit().lane (NoteCurveLane::timbre) = { { 0, 0.5f } }; break; }
    }
}
} // namespace undo190sp

// The history's copies (taken as AudioEngine::saveUndoStep takes them, inside ShareCopies) hold exactly the song they were
// taken from, whatever is edited after them; walking back restores each state, walking forward again the last one
TEST (undo190sp_history_copies_are_exact_after_random_edits)
{
    using namespace lynx;
    for (unsigned seed = 1; seed <= 20; ++seed)
    {
        std::mt19937 rng (seed);
        auto song = undo190sp::sampleSong();
        std::deque<Song> history; // the copies the history keeps
        std::vector<Song> expected; // deep copies of the same states, for the check
        for (int step = 0; step < 60; ++step)
        {
            {
                const ShareCopies scope;
                history.push_back (song);
            }
            expected.push_back (song); // (no scope: deep)
            const auto edits = 1 + (int) (rng() % 3);
            for (int e = 0; e < edits; ++e)
                undo190sp::randomEdit (song, rng);
        }
        const auto end = song;
        auto ok = true;
        // undo all: each copy is its state
        for (std::size_t i = history.size(); i-- > 0;)
            ok = ok && undo190sp::same (history[i], expected[i]);
        CHECK (ok);
        // the copies still share with their neighbours what nobody changed (the point of the change)
        std::size_t sharedNotes = 0, totalNotes = 0;
        for (std::size_t i = 1; i < history.size(); ++i)
            for (std::size_t p = 0; p < std::min (history[i].patterns.size(), history[i - 1].patterns.size()); ++p)
                if (! history[i].patterns[p].notes.empty()) // (an empty list holds no buffer: nothing to share)
                {
                    ++totalNotes;
                    sharedNotes += history[i].patterns[p].notes.sharesWith (history[i - 1].patterns[p].notes) ? 1 : 0;
                }
        CHECK (sharedNotes * 2 > totalNotes);
        // the walk back as the engine does it (each state moved out of the history, the current one moved in its place),
        // then forward again: the first state, then the last
        std::deque<Song> redo;
        auto current = song;
        while (! history.empty())
        {
            redo.push_back (std::move (current));
            current = std::move (history.back());
            history.pop_back();
        }
        CHECK (undo190sp::same (current, expected.front()));
        while (! redo.empty())
        {
            history.push_back (std::move (current));
            current = std::move (redo.back());
            redo.pop_back();
        }
        CHECK (undo190sp::same (current, end));
        // an edit of a restored state never reaches the copies it shares with
        auto restored = history.back();
        undo190sp::randomEdit (current, rng);
        CHECK (undo190sp::same (history.back(), restored));
    }
}

// The history's byte count: a step counts what the step before it does not hold (songbytes::songAfter)
TEST (undo190sp_history_bytes_count_only_what_a_step_holds)
{
    using namespace lynx;
    auto song = undo190sp::sampleSong();
    song.patterns[0].notes.resize (20000);
    Song first, second;
    {
        const ShareCopies scope;
        first = song;
    }
    song.patterns[1].notes[0].key = 70; // (one small pattern copied; the 20,000 notes stay shared)
    {
        const ShareCopies scope;
        second = song;
    }
    const auto whole = songbytes::song (second);
    const auto after = songbytes::songAfter (second, &first);
    CHECK (whole > 20000 * sizeof (Note));
    CHECK (after < whole - 19000 * sizeof (Note));
    CHECK (after > 40 * sizeof (Note)); // (pattern 2's notes are its own)
    CHECK (songbytes::songAfter (second, nullptr) == whole);
}
