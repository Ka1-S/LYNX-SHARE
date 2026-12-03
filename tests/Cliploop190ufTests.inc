// Round 190uf (Discord, sidthenugget, 0.1.32: "stretched clips don't loop properly in latest" — "fill one or 2 bars,
// stretch the clip 3-4 times and you will see there is a big gap between where it should loop (bar 3)").
// A track clip drawn with the pencil (as long as the last clip resized on its track) and the Simple layout's empty 4-bar
// instrument / pads clip took the drawn length as the pattern's SET length: 2 bars written into an 8-bar clip repeated
// after 8 bars. Pattern::draftLength: the drawn length holds while the pattern is empty, then the notes' length (FL's
// automatic length: their end in whole bars). Also the .flp export of a clip that is not at its pattern's length.
#include "core/FlpExport.h"
#include "core/RackOps.h"
#include "core/SimpleTracks.h"
#include "core/TrackClips.h"

namespace cliploop190uf
{
using lynx::ppq;
constexpr std::int64_t bar = 4 * ppq;

struct LoopFlag
{
    explicit LoopFlag (bool on) : was (lynx::stretchedClipsLoop()) { lynx::setStretchedClipsLoop (on); }
    ~LoopFlag() { lynx::setStretchedClipsLoop (was); }
    bool was;
};

inline lynx::Note note (std::int64_t start, int key, int channel = 0)
{
    lynx::Note n;
    n.start = start;
    n.length = ppq / 2;
    n.key = key;
    n.channel = channel;
    return n;
}

// eight notes on the beats of the first 2 bars, as the Piano roll writes them (its growSetLengthToNotes after the edit)
inline void writeTwoBars (lynx::Song& s, int pattern, int channel = 0)
{
    auto& p = s.patterns[(std::size_t) pattern];
    const auto before = lynx::notesEnd (p);
    for (int k = 0; k < 8; ++k)
        p.notes.push_back (note (k * ppq, 60 + k, channel));
    p.sortNotes();
    lynx::growSetLengthToNotes (p, before, s.barTicks());
}

// a song with one instrument track whose clips own their notes
inline lynx::Song trackSong()
{
    using namespace lynx;
    auto s = Song::makeDefault();
    s.channels.resize (1);
    s.channels[0].instrument = InstrumentKind::synth;
    s.playlist.clear();
    s.patterns.clear();
    s.mode = PlayMode::song;
    s.playlistTracks.resize (std::max<std::size_t> (s.playlistTracks.size(), 2));
    s.playlistTracks[0].mode = PlaylistTrackMode::instrument;
    s.playlistTracks[0].channel = 0;
    s.playlistTracks[0].ownClips = true;
    return s;
}

inline lynx::Clip clipOf (int pattern, std::int64_t start, std::int64_t length)
{
    lynx::Clip c;
    c.kind = lynx::ClipKind::pattern;
    c.pattern = pattern;
    c.track = 0;
    c.start = start;
    c.length = length;
    return c;
}

// the bars (from 0) in which key 60 starts when the song plays once (48 kHz, 512-sample blocks)
inline std::vector<int> barsWithDownbeat (const lynx::Song& s)
{
    using namespace lynx;
    const auto tps = ticksPerSample (s.bpm, 48000.0);
    const auto index = makeScheduleIndex (s);
    std::vector<int> bars;
    for (double t = 0.0; t < (double) (s.songLength() + bar); t += 512 * tps)
    {
        EventBuffer ev;
        scheduleSong (s, t, 512, tps, ev, t == 0.0, &index, false);
        for (const auto& e : ev)
            if (e.type == NoteEvent::Type::on && e.key == 60)
                bars.push_back ((int) (std::llround (t + e.sampleOffset * tps) / bar));
    }
    return bars;
}
} // namespace cliploop190uf

TEST (cliploop190uf_a_track_clip_drawn_8_bars_long_repeats_its_2_written_bars_from_bar_3)
{
    using namespace cliploop190uf;
    const LoopFlag loops (true);
    auto s = trackSong();
    // the pencil after an 8-bar clip was resized on the track: an empty clip of 8 bars (a draft)
    const auto p = lynx::trackclips::newClip (s, 0, 8 * bar);
    CHECK (s.patterns[(std::size_t) p].draftLength);
    CHECK (s.patterns[(std::size_t) p].effectiveLength (s.meter()) == 8 * bar); // empty: the drawn length holds
    s.playlist.push_back (clipOf (p, 0, 8 * bar));
    writeTwoBars (s, p);
    CHECK (s.patterns[(std::size_t) p].effectiveLength (s.meter()) == 2 * bar); // the notes' length
    CHECK (s.patterns[(std::size_t) p].setLength() == 0);
    // stretched to 16 bars: a pass every 2 bars, no gap (0.1.32: bars 0 and 8 only)
    s.playlist.edit()[0].length = 16 * bar;
    CHECK (barsWithDownbeat (s) == (std::vector<int> { 0, 2, 4, 6, 8, 10, 12, 14 }));
    // 0.1.32's set length, for the record: the gap the report saw
    auto old = s;
    old.patterns[(std::size_t) p].draftLength = false;
    CHECK (barsWithDownbeat (old) == (std::vector<int> { 0, 8 }));
    // option off (FL Studio): once, then silence
    {
        const LoopFlag fl (false);
        CHECK (barsWithDownbeat (s) == (std::vector<int> { 0 }));
    }
}

TEST (cliploop190uf_the_simple_layouts_empty_4_bars_give_way_to_the_notes)
{
    using namespace cliploop190uf;
    using namespace lynx;
    const LoopFlag loops (true);
    auto s = Song::makeDefault();
    simpletracks::Request q;
    q.kind = simpletracks::Kind::instrument;
    ChannelDef synth;
    synth.instrument = InstrumentKind::synth;
    q.channel = synth;
    q.emptyBars = 4; // (SimpleWorkflow's Instrument)
    const auto r = simpletracks::addTrack (s, q);
    CHECK (r.pattern >= 0 && ! r.channels.empty());
    if (r.pattern < 0 || r.channels.empty())
        return;
    const auto& made = s.patterns[(std::size_t) r.pattern];
    CHECK (made.draftLength && made.effectiveLength (s.meter()) == 4 * bar);
    std::size_t clip = 0;
    for (std::size_t i = 0; i < s.playlist.size(); ++i)
        if (s.playlist[i].pattern == r.pattern)
            clip = i;
    CHECK (s.playlist[clip].length == 4 * bar);
    writeTwoBars (s, r.pattern, r.channels[0]);
    CHECK (s.patterns[(std::size_t) r.pattern].effectiveLength (s.meter()) == 2 * bar);
    // ensurePattern (the dock's "a pattern to write into") makes a draft too
    int track = -1;
    for (int t = 0; t < (int) s.playlistTracks.size(); ++t)
        if (s.playlistTracks[(std::size_t) t].channel == r.channels[0])
            track = t;
    auto fresh = s;
    fresh.playlist.clear();
    fresh.patterns.erase (fresh.patterns.begin() + r.pattern);
    if (track >= 0)
    {
        const auto p = simpletracks::ensurePattern (fresh, track, 4);
        CHECK (p >= 0 && fresh.patterns[(std::size_t) p].draftLength && fresh.patterns[(std::size_t) p].effectiveLength (fresh.meter()) == 4 * bar);
    }
}

TEST (cliploop190uf_writing_into_a_drawn_clip_keeps_the_clip_as_drawn_and_a_short_one_grows)
{
    using namespace cliploop190uf;
    auto s = trackSong();
    // an 8-bar draft written with 2 bars: the clip stays 8 bars (followPatternLengths does not shrink a drawn clip)
    const auto a = lynx::trackclips::newClip (s, 0, 8 * bar);
    s.playlist.push_back (clipOf (a, 0, 8 * bar));
    {
        const auto before = lynx::patternLengths (s);
        writeTwoBars (s, a);
        lynx::followPatternLengths (before, s);
        CHECK (s.playlist[0].length == 8 * bar);
    }
    // a 1-bar draft written with 2 bars: the clip at the pattern's length grows with it (as since round 190ra)
    const auto b = lynx::trackclips::newClip (s, 0, bar);
    s.playlist.push_back (clipOf (b, 20 * bar, bar));
    {
        const auto before = lynx::patternLengths (s);
        writeTwoBars (s, b);
        lynx::followPatternLengths (before, s);
        CHECK (s.playlist[1].length == 2 * bar);
    }
}

TEST (cliploop190uf_a_length_the_user_sets_is_kept)
{
    using namespace cliploop190uf;
    const LoopFlag loops (true);
    auto s = trackSong();
    const auto p = lynx::trackclips::newClip (s, 0, bar);
    s.playlist.push_back (clipOf (p, 0, 16 * bar));
    writeTwoBars (s, p);
    // the Channel rack's Length / the pattern menu: 4 bars, the pattern's own (MainComponent: draftLength = false)
    auto& pattern = s.patterns[(std::size_t) p];
    pattern.lengthTicks = 4 * bar;
    pattern.draftLength = false;
    CHECK (pattern.effectiveLength (s.meter()) == 4 * bar && pattern.setLength() == 4 * bar);
    CHECK (barsWithDownbeat (s) == (std::vector<int> { 0, 4, 8, 12 }));
    // an FL pattern (never a draft) with a set length: as before
    lynx::Pattern fl;
    fl.lengthTicks = 4 * bar;
    fl.notes.push_back (note (0, 60));
    CHECK (! fl.draftLength && fl.setLength() == 4 * bar && fl.effectiveLength ({}) == 4 * bar);
    // a draft emptied again holds its drawn length again
    lynx::Pattern draft;
    draft.lengthTicks = 8 * bar;
    draft.draftLength = true;
    draft.notes.push_back (note (0, 60));
    CHECK (draft.effectiveLength ({}) == bar);
    draft.notes.clear();
    CHECK (draft.effectiveLength ({}) == 8 * bar);
    // growSetLengthToNotes leaves a draft with notes alone (it is automatic already)
    draft.notes.push_back (note (5 * bar, 60));
    CHECK (! lynx::growSetLengthToNotes (draft, 0, bar) && draft.lengthTicks == 8 * bar && draft.effectiveLength ({}) == 6 * bar);
}

TEST (cliploop190uf_flp_export_gives_a_clip_off_its_patterns_length_its_section)
{
    using namespace cliploop190uf;
    using namespace lynx;
    // FL 2026 reads a pattern clip without a section (start / end −1) as its pattern's length (/R, round 190uf): a
    // stretched or shortened clip must carry its section, as FL saves one
    auto s = Song::makeDefault();
    s.patterns.clear();
    s.playlist.clear();
    for (int k = 0; k < 4; ++k)
    {
        Pattern p;
        p.name = "P" + std::to_string (k + 1);
        for (int b = 0; b < 8; ++b)
            p.notes.push_back (note (b * ppq, 60));
        if (k == 3)
            p.lengthTicks = 4 * bar; // a set length
        s.patterns.push_back (p);
    }
    const std::int64_t lengths[] = { 2 * bar, 8 * bar, bar, 4 * bar };
    for (int k = 0; k < 4; ++k)
    {
        auto c = clipOf (k, 0, lengths[k]);
        c.track = k;
        s.playlist.push_back (c);
    }
    flpexport::Report report;
    const auto project = flpexport::toProject (s, {}, report);
    const auto ppqFl = (std::int32_t) project.header.ppq;
    std::map<int, std::pair<std::int32_t, std::int32_t>> sections;
    for (const auto& arr : project.arrangements)
        for (const auto& it : arr.items)
            if (it.kind == flp::PlaylistItem::Kind::pattern)
                sections[it.index] = { it.patternStartTick, it.patternEndTick };
    CHECK (sections[1] == std::make_pair (-1, -1));             // at its own length: FL's "no section"
    CHECK (sections[2] == std::make_pair (0, 8 * 4 * ppqFl));   // stretched 4x
    CHECK (sections[3] == std::make_pair (0, 4 * ppqFl));       // shortened to 1 bar
    CHECK (sections[4] == std::make_pair (0, 4 * 4 * ppqFl));   // a set length: always its section
    // and back
    const auto again = importFlp (project);
    CHECK (again.playlist.size() == 4);
    for (const auto& c : again.playlist)
        CHECK (c.offset == 0 && c.length == lengths[c.track]);
}

TEST (cliploop190uf_a_drafts_length_goes_to_flp_as_automatic_once_written)
{
    using namespace cliploop190uf;
    using namespace lynx;
    auto s = trackSong();
    const auto empty = trackclips::newClip (s, 0, 4 * bar);
    const auto filled = trackclips::newClip (s, 0, 8 * bar);
    writeTwoBars (s, filled);
    s.playlist.push_back (clipOf (empty, 0, 4 * bar));
    s.playlist.push_back (clipOf (filled, 4 * bar, 8 * bar));
    flpexport::Report report;
    const auto project = flpexport::toProject (s, {}, report);
    std::map<int, std::uint32_t> fixed; // (FL's pattern number = LYNX's index + 1, as the clips' items say)
    for (const auto& p : project.patterns)
        fixed[p.index] = p.fixedLength;
    CHECK (fixed.count (filled + 1) == 1 && fixed[filled + 1] == 0u); // FL's automatic length: its 2 bars
    CHECK (fixed.count (empty + 1) == 1 && fixed[empty + 1] > 0u);    // empty: the drawn 4 bars
}
