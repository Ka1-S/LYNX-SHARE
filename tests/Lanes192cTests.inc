// Round 192c (Discussion 534): what the Piano roll's lane chooser lists (src/core/LaneTargets.h).
TEST (lanes192c_the_channels_controls_are_always_listed)
{
    using namespace lynx;
    using K = AutomationTargetKind;
    Song song;
    song.mixer = Song::defaultMixer (2);
    for (int c = 0; c < 2; ++c)
    {
        song.channels.emplace_back();
        song.channels.back().instrument = InstrumentKind::kick;
    }
    Pattern pattern;
    const AutomationTarget pan { K::channelPan, 1, 0, 0 }, volume { K::channelVolume, 1, 0, 0 }, pitch { K::channelParam, 1, 0, channelPitchParam };
    const auto empty = lanetargets::list (song, pattern, 1, {}, {});
    CHECK (empty.channel == 3 && empty.pattern == 0 && empty.recent == 0);
    CHECK (empty.targets == std::vector<AutomationTarget> ({ pan, volume, pitch }));

    // a control is listed once: the channel's own stays among those, with events or moved last
    const AutomationTarget tempo { K::tempo, 0, 0, 0 }, other { K::channelVolume, 0, 0, 0 }, master { K::mixerVolume, 0, 0, 0 };
    eventedit::setEvent (eventedit::laneFor (pattern, volume), 0, 0.5f);
    eventedit::setEvent (eventedit::laneFor (pattern, other), 0, 0.5f);
    eventedit::laneFor (pattern, master); // (no events: not a control of the pattern)
    const auto full = lanetargets::list (song, pattern, 1, { volume, tempo, other }, { tempo });
    CHECK (full.targets == std::vector<AutomationTarget> ({ pan, volume, pitch, other, tempo }));
    CHECK (full.channel == 3 && full.pattern == 2 && full.recent == 0);
    const auto recent = lanetargets::list (song, pattern, 1, { master, volume }, {});
    CHECK (recent.recent == 1 && recent.targets.back() == master && recent.find (other) == 3 && recent.find (tempo) == -1);

    // no such channel: none of its controls
    CHECK (lanetargets::list (song, Pattern(), 7, {}, {}).targets.empty());
    CHECK (lanetargets::ofChannel (pan) && lanetargets::ofChannel (volume) && lanetargets::ofChannel (pitch) && ! lanetargets::ofChannel (master)
           && ! lanetargets::ofChannel (AutomationTarget { K::channelParam, 1, 0, 3 }));
}

// Round 192c (Discussion 534): an automation clip of the Playlist under the Piano roll's notes (src/core/RollClips.h). What the
// lane shows at each note is checked against the engine: the scheduler says when the note sounds, the renderer what the
// clip's control has then.
namespace lanes192c
{
inline lynx::Clip patternClip (std::int64_t start, std::int64_t length, std::int64_t offset = 0, int track = 4)
{
    lynx::Clip c;
    c.kind = lynx::ClipKind::pattern;
    c.pattern = 0;
    c.track = track;
    c.start = start;
    c.length = length;
    c.offset = offset;
    return c;
}

inline lynx::Clip automationClip (int automation, std::int64_t start, std::int64_t length, std::int64_t offset = 0, int track = 1)
{
    auto c = patternClip (start, length, offset, track);
    c.kind = lynx::ClipKind::automation;
    c.automation = automation;
    return c;
}

// one bar, a note on every beat's third (each its own key); automation 0 = the channel's volume, a rise, a drop and a hold
inline lynx::Song song()
{
    using namespace lynx;
    Song s;
    s.mode = PlayMode::song;
    s.mixer = Song::defaultMixer (2);
    s.channels.clear();
    s.channels.emplace_back();
    s.channels[0].instrument = InstrumentKind::kick;
    s.patterns.clear();
    s.playlist.clear();
    s.automations.clear();
    auto& p = s.patterns.emplace_back();
    p.lengthTicks = 4 * ppq;
    for (int i = 0; i < 12; ++i)
    {
        Note n;
        n.channel = 0;
        n.key = 40 + i;
        n.start = i * ppq / 3;
        n.length = ppq / 6;
        p.notes.push_back (n);
    }
    Automation a;
    a.name = "Kick volume";
    a.target = { AutomationTargetKind::channelVolume, 0, 0, 0 };
    AutomationPoint from, top, held, end;
    from.value = 0.1f;
    top.tick = 5 * ppq;
    top.value = 0.9f;
    held.tick = 6 * ppq;
    held.value = 0.3f;
    held.tension = 0.5f;
    end.tick = 16 * ppq;
    end.value = 0.8f;
    a.points = std::vector<AutomationPoint> { from, top, held, end };
    s.automations.push_back (a);
    return s;
}

// every note of the lane's place against the engine: how many had a value, -1 at the first that differs
// (slot: where the engine has the control's value, the highest of the automations that share it)
inline int againstTheEngineTimed (const lynx::Song& s, const lynx::rollclips::Place& place, const lynx::rollclips::Lane& lane, int slot)
{
    using namespace lynx;
    const auto state = RackState::build (s, nullptr, 48000.0);
    const auto index = makeScheduleIndex (s);
    int compared = 0;
    for (const auto& n : s.patterns[0].notes)
    {
        const auto at = place.origin + n.start;
        const auto shown = n.start >= place.from && n.start < place.to;
        if (! shown)
            continue;
        // it sounds there: a block of one tick
        EventBuffer events;
        scheduleSong (s, (double) at, 1, 1.0, events, false, &index, false);
        if (std::none_of (events.begin(), events.end(), [&n] (const NoteEvent& e) { return e.type == NoteEvent::Type::on && e.key == n.key; }))
        {
            std::printf ("  the note at %d does not sound at %d\n", (int) n.start, (int) at);
            return -1;
        }
        const auto* piece = rollclips::pieceAt (lane, (double) at);
        if (piece == nullptr)
            continue;
        RackRenderer renderer;
        renderer.prepare (48000.0, 64);
        std::vector<float> l (1), r (1);
        renderer.process (state.get(), true, (double) at, 1, l.data(), r.data());
        // (LYNX's own timing: the clip's value where the note starts. An imported FL project, round 190tk: the clip is read at
        // the end of FL's tick, for the whole tick)
        const auto flTick = flAutomationTicksOf (s);
        const auto read = flTick > 0.0 ? std::min ((std::floor ((double) at / flTick) + 1.0) * flTick, (double) s.playlist[(std::size_t) piece->clip].end()) : (double) at;
        const auto heard = renderer.automationValueForCheck (slot), drawn = rollclips::valueAt (s, lane, *piece, read);
        if (! (std::abs (heard - drawn) < 1.0e-4f))
        {
            std::printf ("  the note at %d: the engine has %.4f, the lane %.4f\n", (int) n.start, (double) heard, (double) drawn);
            return -1;
        }
        ++compared;
    }
    return compared;
}

// ...with LYNX's own timing and as an imported FL project
inline int againstTheEngine (const lynx::Song& s, const lynx::rollclips::Place& place, const lynx::rollclips::Lane& lane, int slot = -1)
{
    auto fl = s;
    fl.flAutomationPpq = 96;
    const auto own = againstTheEngineTimed (s, place, lane, slot < 0 ? lane.automation : slot), imported = againstTheEngineTimed (fl, place, lane, slot < 0 ? lane.automation : slot);
    if (own != imported)
        std::printf ("  notes compared: %d with LYNX's timing, %d with FL's\n", own, imported);
    return own == imported ? own : -1;
}
} // namespace lanes192c

TEST (lanes192c_a_clips_curve_under_the_notes_is_what_they_play_with)
{
    using namespace lynx;
    using namespace lanes192c;
    constexpr auto bar = 4 * (std::int64_t) ppq;

    // a clip over the whole pattern
    auto s = song();
    s.playlist = std::vector<Clip> { patternClip (bar, bar), automationClip (0, 0, 4 * bar) };
    auto place = rollclips::placeOf (s, 0, 0.0);
    CHECK (place.clip == 0 && ! place.atPosition && place.origin == bar && place.from == 0 && place.to == bar);
    auto lanes = rollclips::lanesAt (s, place);
    CHECK (lanes.size() == 1 && lanes[0].automation == 0 && lanes[0].name == "Kick volume");
    auto lane = rollclips::laneOf (s, place, 0);
    CHECK (lane.pieces == std::vector<rollclips::Piece> ({ { 1, bar, 2 * bar } }));
    CHECK (againstTheEngine (s, place, lane) == 12);

    // the pattern's clip cut at both ends, the automation's cut at its start: its curve goes on under the later notes
    s.playlist = std::vector<Clip> { patternClip (bar + 480, 2 * ppq, 960), automationClip (0, bar, 3 * ppq, 2 * ppq) };
    place = rollclips::placeOf (s, 0, 0.0);
    CHECK (place.origin == bar - 480 && place.from == 960 && place.to == 960 + 2 * ppq);
    lane = rollclips::laneOf (s, place, 0);
    CHECK (againstTheEngine (s, place, lane) == 6);
    CHECK (rollclips::songTickOf (s, lane.pieces.at (0), 5 * ppq) == bar + 3 * ppq && rollclips::pointTickOf (s, lane.pieces[0], bar + 3 * ppq) == 5 * ppq);

    // only a part of the pattern covered: a curve there, none beside it
    s.playlist = std::vector<Clip> { patternClip (0, bar), automationClip (0, ppq, ppq) };
    place = rollclips::placeOf (s, 0, 0.0);
    lane = rollclips::laneOf (s, place, 0);
    CHECK (lane.pieces == std::vector<rollclips::Piece> ({ { 1, ppq, 2 * ppq } }) && againstTheEngine (s, place, lane) == 4); // (the last on its end)
    CHECK (rollclips::pieceAt (lane, ppq - 1.0) == nullptr && rollclips::pieceAt (lane, 2.0 * ppq) == &lane.pieces[0] && rollclips::pieceAt (lane, 2.0 * ppq + 1.0) == nullptr);

    // a clip longer than its pattern: the pass the song position is in, else the first
    s.playlist = std::vector<Clip> { patternClip (bar, 3 * bar, 960), automationClip (0, 0, 5 * bar) };
    if (stretchedClipsLoop())
        for (const auto at : { 0.0, bar + 100.0, 2.0 * bar, 3.0 * bar + 10.0, 4.0 * bar - 1.0 })
        {
            place = rollclips::placeOf (s, 0, at);
            CHECK (place.valid() && place.atPosition == (at >= (double) bar) && place.to <= bar);
            CHECK (! place.atPosition || ((double) (place.origin + place.from) <= at && at < (double) (place.origin + place.to)));
            CHECK (againstTheEngine (s, place, rollclips::laneOf (s, place, 0)) == (place.from == 0 ? place.to == bar ? 12 : 3 : 9));
        }

    // two of its clips over each other: the one that started last, then the first goes on
    s.playlist = std::vector<Clip> { patternClip (0, bar), automationClip (0, 0, bar), automationClip (0, ppq, ppq, 3 * ppq, 2) };
    place = rollclips::placeOf (s, 0, 0.0);
    lane = rollclips::laneOf (s, place, 0);
    CHECK (lane.pieces == std::vector<rollclips::Piece> ({ { 1, 0, ppq }, { 2, ppq, 2 * ppq }, { 1, 2 * ppq, bar } }));
    CHECK (rollclips::lanesAt (s, place).size() == 1 && againstTheEngine (s, place, lane) == 12);

    // the tempo changes inside: the lane is on the song's ticks, as the notes are
    s.playlist = std::vector<Clip> { patternClip (bar, bar), automationClip (0, 0, 4 * bar), automationClip (1, bar, bar, 0, 3) };
    Automation tempo;
    tempo.name = "Tempo";
    tempo.target.kind = AutomationTargetKind::tempo;
    AutomationPoint slow, fast;
    slow.value = valueFromTempo (90.0);
    fast.tick = bar;
    fast.value = valueFromTempo (180.0);
    tempo.points = std::vector<AutomationPoint> { slow, fast };
    s.automations.push_back (tempo);
    place = rollclips::placeOf (s, 0, 0.0);
    lanes = rollclips::lanesAt (s, place);
    CHECK (lanes.size() == 2 && lanes[0].track == 1 && lanes[1].track == 3 && lanes[1].start == bar);
    // two of one name can be told apart: by the track, on one track by the bar as well; one automation used twice is one
    using Needs = rollclips::NameNeeds;
    CHECK (rollclips::nameNeeds (lanes, lanes[0]) == Needs::nothing && rollclips::nameNeeds (lanes, lanes[1]) == Needs::nothing);
    lanes[1].name = lanes[0].name;
    CHECK (rollclips::nameNeeds (lanes, lanes[0]) == Needs::track && rollclips::nameNeeds (lanes, lanes[1]) == Needs::track);
    lanes[1].track = lanes[0].track;
    CHECK (rollclips::nameNeeds (lanes, lanes[0]) == Needs::trackAndBar && rollclips::nameNeeds (lanes, lanes[1]) == Needs::trackAndBar);
    CHECK (againstTheEngine (s, place, rollclips::laneOf (s, place, 0)) == 12 && againstTheEngine (s, place, rollclips::laneOf (s, place, 1)) == 12);

    // the LFO and the MIN / MAX knobs are in the curve
    s = song();
    s.playlist = std::vector<Clip> { patternClip (bar, bar), automationClip (0, 240, 4 * bar) };
    s.automations[0].lfo.on = true;
    s.automations[0].lfo.level = 100;
    s.automations[0].lfo.speed = 30000;
    place = rollclips::placeOf (s, 0, 0.0);
    CHECK (againstTheEngine (s, place, rollclips::laneOf (s, place, 0)) == 12);
}

TEST (lanes192c_two_automations_of_one_control)
{
    using namespace lynx;
    using namespace lanes192c;
    using Pieces = std::vector<rollclips::Piece>;
    constexpr auto bar = 4 * (std::int64_t) ppq;
    auto s = song();
    s.automations.push_back (Automation (s.automations[0]));
    s.automations[1].name = "Kick volume 2";
    AutomationPoint low;
    low.value = 0.05f;
    s.automations[1].points = std::vector<AutomationPoint> { low };

    // the clip that started last decides, whichever automation it is of (issue #97): each lane is what the engine has where it
    // decides, and knows where its own clip lies under the other's
    s.playlist = std::vector<Clip> { patternClip (0, bar), automationClip (0, 0, bar), automationClip (1, ppq, ppq, 0, 2) };
    const auto place = rollclips::placeOf (s, 0, 0.0);
    auto first = rollclips::laneOf (s, place, 0), second = rollclips::laneOf (s, place, 1);
    CHECK (first.pieces == Pieces ({ { 1, 0, ppq, false }, { 1, 2 * ppq, bar } }) && first.covered == Pieces ({ { 1, ppq, 2 * ppq } }));
    CHECK (second.pieces == Pieces ({ { 2, ppq, 2 * ppq, false } }) && second.covered.empty());
    CHECK (rollclips::isCovered (first, ppq) && ! rollclips::isCovered (first, 2.0 * ppq) && ! rollclips::isCovered (second, ppq));
    // (3 + 6 notes under the first, 3 under the second: the one on a clip's last tick belongs to the clip that decides there)
    CHECK (againstTheEngine (s, place, first, 1) == 9 && againstTheEngine (s, place, second, 1) == 3);

    // two that start together: the lower automation, also when the Playlist has the other first
    s.playlist = std::vector<Clip> { patternClip (0, bar), automationClip (1, 0, bar, 0, 1), automationClip (0, 0, bar, 0, 2) };
    first = rollclips::laneOf (s, place, 0), second = rollclips::laneOf (s, place, 1);
    CHECK (first.pieces == Pieces ({ { 2, 0, bar } }) && second.pieces.empty() && second.covered == Pieces ({ { 1, 0, bar } }));
    CHECK (againstTheEngine (s, place, first, 1) == 12);

    // not covered by one that is muted, of another control, or that an automation lane draws
    s.playlist = std::vector<Clip> { patternClip (0, bar), automationClip (0, 0, bar), automationClip (1, ppq, ppq, 0, 2) };
    auto other = s;
    other.automations[1].muted = true;
    CHECK (rollclips::laneOf (other, place, 0).covered.empty() && againstTheEngine (other, place, rollclips::laneOf (other, place, 0)) == 12);
    other = s;
    other.automations[1].target.kind = AutomationTargetKind::channelPan;
    CHECK (rollclips::laneOf (other, place, 0).covered.empty() && againstTheEngine (other, place, rollclips::laneOf (other, place, 0)) == 12);

    // an automation lane on a muted track, or one without points, draws nothing: its automation's clips play, and cover the others
    other = s;
    other.playlistTracks.resize (6);
    other.playlistTracks[5].lanes.emplace_back();
    other.playlistTracks[5].lanes.back().automation = 1;
    CHECK (rollclips::ownsALane (other, 1) && rollclips::laneOf (other, place, 0).covered.empty()
           && againstTheEngine (other, place, rollclips::laneOf (other, place, 0)) == 12);
    other.playlistTracks[5].muted = true;
    CHECK (! rollclips::ownsALane (other, 1) && rollclips::laneOf (other, place, 0).covered == Pieces ({ { 1, ppq, 2 * ppq } })
           && againstTheEngine (other, place, rollclips::laneOf (other, place, 0), 1) == 9);

    // Performance mode: a clip before the song's start plays only when it is launched
    auto stage = s;
    stage.performanceMode = true;
    Marker start;
    start.tick = bar;
    start.action = Marker::songStart;
    stage.markers() = { start };
    CHECK (stage.performanceZoneEnd() == bar && rollclips::laneOf (stage, place, 0).pieces.empty() && rollclips::lanesAt (stage, place).empty());
    stage.performanceMode = false;
    CHECK (rollclips::laneOf (stage, place, 0).pieces.size() == 2 && rollclips::lanesAt (stage, place).size() == 2);
}

TEST (lanes192c_which_place_and_which_clips)
{
    using namespace lynx;
    using namespace lanes192c;
    constexpr auto bar = 4 * (std::int64_t) ppq;
    auto s = song();

    // used nowhere: no place, nothing in the list
    s.playlist = std::vector<Clip> { automationClip (0, 0, bar) };
    CHECK (! rollclips::placeOf (s, 0, 0.0).valid() && rollclips::lanesAt (s, rollclips::placeOf (s, 0, 0.0)).empty());

    // the ruler's rule: the clip at the song position (the upper track first), else the earliest
    s.playlist = std::vector<Clip> { patternClip (4 * bar, bar, 0, 6), patternClip (2 * bar, bar, 0, 5), patternClip (4 * bar, bar, 0, 3), automationClip (0, 0, 8 * bar) };
    for (const auto at : { 0.0, 2.0 * bar + 5.0, 3.0 * bar, 4.0 * bar + 5.0 })
    {
        const auto place = rollclips::placeOf (s, 0, at);
        CHECK (transportedit::patternSeekTarget (s, 0, 0.0, at) == (double) (place.origin + place.from));
        CHECK (place.clip == (at > 4.0 * bar ? 2 : 1) && place.atPosition == (at != 0.0 && at != 3.0 * bar));
    }

    // not what does not play: a muted clip, track or automation, one that only touches the pattern's clip
    const auto place = rollclips::placeOf (s, 0, 0.0);
    CHECK (rollclips::lanesAt (s, place).size() == 1);
    auto muted = s;
    muted.playlist[3].muted = true;
    CHECK (rollclips::lanesAt (muted, place).empty());
    muted = s;
    muted.automations[0].muted = true;
    CHECK (rollclips::lanesAt (muted, place).empty() && rollclips::laneOf (muted, place, 0).pieces.empty());
    muted = s;
    muted.playlist[3] = automationClip (0, 3 * bar, bar);
    CHECK (rollclips::lanesAt (muted, place).empty());

    // the clip shown is found again when others come and go
    const auto shown = rollclips::laneOf (s, place, 0);
    auto edited = s;
    Automation other;
    other.name = "Pan";
    other.target = { AutomationTargetKind::channelPan, 0, 0, 0 };
    edited.automations.insert (edited.automations.begin(), other);
    CHECK (rollclips::find (s, shown) == 0 && rollclips::find (edited, shown) == 1);
    edited.automations.pop_back();
    CHECK (rollclips::find (edited, shown) == -1);
}
