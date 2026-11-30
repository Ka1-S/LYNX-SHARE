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

// ---- Round 190sz (0.1.33 perf block E part 2, QUEUE item 54): the channel list, the mixer, the effect slots, the other
// arrangements' clips and the plugin states are shared too; a container copied because it was shared keeps the
// containers inside its elements shared (only the level that is changed is copied) ----

TEST (undo190sz_cowstring_copies_and_shares)
{
    using namespace lynx;
    CowString a = std::string (1000, 'A');
    auto deep = a;
    CHECK (! deep.sharesWith (a) && deep == a);
    CowString shared;
    {
        const ShareCopies scope;
        shared = a;
    }
    CHECK (shared.sharesWith (a));
    a = std::string (999, 'B'); // (an assignment over a shared text leaves the other side alone)
    CHECK (! shared.sharesWith (a) && shared.size() == 1000 && shared.str() == std::string (1000, 'A') && a.size() == 999);
    {
        const ShareCopies scope;
        shared = a;
    }
    a.edit()[0] = 'C';
    CHECK (a.str()[0] == 'C' && shared.str()[0] == 'B' && shared.size() == 999);
    {
        const ShareCopies scope;
        shared = a;
    }
    a.clear();
    CHECK (a.empty() && shared.size() == 999);
    const std::string& asString = shared; // (reads as a const std::string&)
    CHECK (asString.size() == 999 && shared.c_str()[1] == 'B' && shared == std::string (asString));
    CowString none;
    CHECK (none.empty() && none.identity() == nullptr && none.str().empty() && none == "");
}

TEST (undo190sz_a_copied_list_keeps_its_elements_containers_shared)
{
    using namespace lynx;
    CowVector<ChannelDef> channels (3);
    for (std::size_t i = 0; i < 3; ++i)
    {
        channels[i].pluginState.assign (4096, (std::uint8_t) i);
        channels[i].plugin.state = std::string (2048, (char) ('A' + i));
        channels[i].patcher.nodes.resize (2);
    }
    CowVector<ChannelDef> history;
    {
        const ShareCopies scope;
        history = channels;
    }
    CHECK (history.sharesWith (channels));
    const auto copies0 = cowdetail::sharedCopies().load();
    channels[1].volume = 0.25f; // (the list is copied; every channel's state and graph stay shared)
    CHECK (! history.sharesWith (channels) && cowdetail::sharedCopies().load() == copies0 + 1);
    for (std::size_t i = 0; i < 3; ++i)
        CHECK (channels[i].pluginState.sharesWith (history[i].pluginState) && channels[i].plugin.state.sharesWith (history[i].plugin.state)
               && channels[i].patcher.nodes.sharesWith (history[i].patcher.nodes));
    CHECK (history[1].volume != 0.25f && channels[1].volume == 0.25f);
    channels[2].pluginState[0] = 9; // (now that one state is copied, the rest stays shared)
    CHECK (! channels[2].pluginState.sharesWith (history[2].pluginState) && history[2].pluginState[0] == 2 && channels[2].pluginState[0] == 9);
    CHECK (channels[0].pluginState.sharesWith (history[0].pluginState) && channels[2].plugin.state.sharesWith (history[2].plugin.state));
    // a deep copy (no scope: the audio thread's, an export's) shares nothing, at any level
    const auto deep = channels;
    for (std::size_t i = 0; i < 3; ++i)
        CHECK (! deep[i].pluginState.sharesWith (channels[i].pluginState) && ! deep[i].plugin.state.sharesWith (channels[i].plugin.state)
               && deep[i] == channels[i]);
}

namespace undo190sz
{
using namespace lynx;

inline Song sampleSong()
{
    auto s = undo190sp::sampleSong();
    if (s.mixer.size() < 4)
        s.mixer.resize (4);
    for (std::size_t t = 1; t < 4; ++t)
        for (int e = 0; e < 2; ++e)
        {
            EffectSlot slot;
            slot.state.assign (512, (std::uint8_t) (t * 3 + (std::size_t) e));
            slot.plugin.state = std::string (700, (char) ('a' + e));
            s.mixer[t].effects.push_back (slot);
        }
    for (std::size_t c = 0; c < s.channels.size(); ++c)
    {
        s.channels[c].pluginState.assign (1024, (std::uint8_t) c);
        s.channels[c].plugin.state = std::string (900, (char) ('A' + c % 20));
    }
    Arrangement other;
    other.name = "Other";
    for (int k = 0; k < 20; ++k)
    {
        Clip clip;
        clip.start = k * ppq;
        clip.length = ppq;
        other.clips.push_back (clip);
    }
    s.arrangements.push_back (other);
    return s;
}

inline bool same (const Song& a, const Song& b)
{
    return undo190sp::same (a, b) && a.arrangements.size() == b.arrangements.size()
           && std::equal (a.arrangements.begin(), a.arrangements.end(), b.arrangements.begin(),
                          [] (const Arrangement& x, const Arrangement& y) { return x.name == y.name && x.clips == y.clips; });
}

// 190sp's edits plus the mixer slots, the plugin states, the slot lists, the channel list and the other arrangements
inline void randomEdit (Song& s, std::mt19937& rng)
{
    const auto pick = [&rng] (std::size_t n) { return n == 0 ? 0 : (std::size_t) (rng() % n); };
    switch (rng() % 10)
    {
        case 0: { auto& t = s.mixer[1 + pick (s.mixer.size() - 1)]; if (! t.effects.empty()) t.effects[pick (t.effects.size())].params[pick (8)] = (float) (rng() % 100) / 100.0f; break; }
        case 1: { auto& t = s.mixer[1 + pick (s.mixer.size() - 1)]; if (! t.effects.empty()) { auto& st = t.effects[pick (t.effects.size())].state; if (! st.empty()) st[pick (st.size())] ^= 1; } break; }
        case 2: { auto& t = s.mixer[1 + pick (s.mixer.size() - 1)]; if (! t.effects.empty()) t.effects[pick (t.effects.size())].plugin.state = std::string (700 + pick (50), 'z'); break; }
        case 3: { auto& c = s.channels[pick (s.channels.size())]; if (! c.pluginState.empty()) c.pluginState[pick (c.pluginState.size())] ^= 2; break; }
        case 4: { auto& c = s.channels[pick (s.channels.size())]; c.plugin.state.edit() += "Q"; break; }
        case 5: { auto& t = s.mixer[1 + pick (s.mixer.size() - 1)]; if (t.effects.size() > 3) t.effects.erase (std::as_const (t.effects).begin()); else t.effects.push_back ({}); break; }
        case 6: { if (s.channels.size() < 40) { s.channels.push_back (s.channels[pick (s.channels.size())]); s.channels.back().name += " copy"; } break; }
        case 7: { if (! s.arrangements.empty() && ! s.arrangements[0].clips.empty()) s.arrangements[0].clips[pick (s.arrangements[0].clips.size())].start += ppq; break; }
        case 8: { s.mixer[pick (s.mixer.size())].volume = (float) (rng() % 100) / 100.0f; break; }
        default: undo190sp::randomEdit (s, rng); break;
    }
}
} // namespace undo190sz

TEST (undo190sz_history_copies_are_exact_after_mixer_and_plugin_state_edits)
{
    using namespace lynx;
    for (unsigned seed = 1; seed <= 20; ++seed)
    {
        std::mt19937 rng (seed + 1000);
        auto song = undo190sz::sampleSong();
        std::deque<Song> history;
        std::vector<Song> expected;
        for (int step = 0; step < 60; ++step)
        {
            {
                const ShareCopies scope;
                history.push_back (song);
            }
            expected.push_back (song);
            const auto edits = 1 + (int) (rng() % 3);
            for (int e = 0; e < edits; ++e)
                undo190sz::randomEdit (song, rng);
        }
        const auto end = song;
        auto ok = true;
        for (std::size_t i = history.size(); i-- > 0;)
            ok = ok && undo190sz::same (history[i], expected[i]);
        CHECK (ok);
        // neighbours share their unchanged plugin states (the point of the change)
        std::size_t sharedStates = 0, states = 0;
        for (std::size_t i = 1; i < history.size(); ++i)
            for (std::size_t c = 0; c < std::min (history[i].channels.size(), history[i - 1].channels.size()); ++c)
            {
                ++states;
                sharedStates += history[i].channels[c].pluginState.sharesWith (history[i - 1].channels[c].pluginState) ? 1 : 0;
            }
        CHECK (sharedStates * 10 > states * 8);
        // the engine's walk back and forward
        std::deque<Song> redo;
        auto current = song;
        while (! history.empty())
        {
            redo.push_back (std::move (current));
            current = std::move (history.back());
            history.pop_back();
        }
        CHECK (undo190sz::same (current, expected.front()));
        while (! redo.empty())
        {
            history.push_back (std::move (current));
            current = std::move (redo.back());
            redo.pop_back();
        }
        CHECK (undo190sz::same (current, end));
        auto restored = history.back();
        undo190sz::randomEdit (current, rng);
        CHECK (undo190sz::same (history.back(), restored));
    }
}

// The byte count of a step skips the shared channel list, mixer, states and arrangements (songbytes::songAfter)
TEST (undo190sz_history_bytes_skip_shared_lists_and_states)
{
    using namespace lynx;
    auto song = undo190sz::sampleSong();
    Song first, second;
    {
        const ShareCopies scope;
        first = song;
    }
    song.mixer[1].volume = 0.5f; // (the mixer list is copied; its slots' effects, states and every channel stay shared)
    {
        const ShareCopies scope;
        second = song;
    }
    const auto whole = songbytes::song (second);
    const auto after = songbytes::songAfter (second, &first);
    CHECK (after * 4 < whole);
    CHECK (after >= second.mixer.size() * sizeof (MixerTrack));
    CHECK (songbytes::songAfter (second, nullptr) == whole);
}

// CowReads (round 190sz): a read through a non-const view inside it reads the shared buffer as it is; a write still copies
TEST (undo190sz_cowreads_reads_without_copying)
{
    using namespace lynx;
    CowVector<ChannelDef> channels (2);
    channels[0].name = "Kick";
    CowVector<ChannelDef> history;
    {
        const ShareCopies scope;
        history = channels;
    }
    const auto copies0 = cowdetail::sharedCopies().load();
    const ChannelDef* seen = cowRead ([&] { return &channels[0]; }); // (a mutable locator used to read)
    CHECK (seen == &std::as_const (history)[0] && channels.sharesWith (history) && cowdetail::sharedCopies().load() == copies0);
    {
        const CowReads reads;
        auto n = 0;
        for (auto& c : channels) // (a non-const loop that only reads)
            n += c.name.size() > 0 ? 1 : 0;
        CHECK (n == 1 && channels.sharesWith (history));
        channels.edit()[1].name = "Snare"; // (a write inside it still copies first)
    }
    CHECK (! channels.sharesWith (history) && std::as_const (history)[1].name.empty() && channels[1].name == "Snare" && channels[0].name == "Kick");
    CHECK (! CowReads::active());
}
