// Round 190tc (0.1.33, FL parity block D part 1): FL's notes of no length (core/NoLength.h; QUEUE-0.1.33 items 5, 18, 24,
// 59). An .flp note of length 0 keeps that state on every channel (round 190oz: generators only); it plays by its channel's
// kind — a generator ends it at the channel's next note, FL's Sampler never sends it an "off" (FL 2026 renders, issues309_190rt
// rel50-2steps and flparity1_190tc art/), a Layer gets a one-step note; FL's "Discard lengths" (Shift+D) makes such notes.

namespace fp190tc
{
inline lynx::ChannelDef samplerChannel (bool flVoice = false)
{
    lynx::ChannelDef c;
    c.instrument = lynx::InstrumentKind::sampler;
    c.samplePath = "tone.wav";
    if (flVoice)
        c.sampler.flChannel.assign (90, 0);
    return c;
}

inline lynx::ChannelDef generatorChannel()
{
    lynx::ChannelDef c;
    c.instrument = lynx::InstrumentKind::threeosc;
    return c;
}

inline lynx::Note step (int channel, std::int64_t at, int key = 60)
{
    lynx::Note n;
    n.start = at;
    n.length = lynx::ticksPerStep;
    n.channel = channel;
    n.key = key;
    n.held = true;
    return n;
}

struct Counts
{
    int on = 0, off = 0;
    float firstLength = 0.0f;
};

inline std::map<int, Counts> countByChannel (const lynx::EventBuffer& ev)
{
    std::map<int, Counts> out;
    for (const auto& e : ev)
    {
        auto& c = out[e.channel];
        if (e.type == lynx::NoteEvent::Type::on)
        {
            if (c.on == 0)
                c.firstLength = e.lengthTicks;
            ++c.on;
        }
        if (e.type == lynx::NoteEvent::Type::off)
            ++c.off;
    }
    return out;
}
} // namespace fp190tc

TEST (fp190tc_flp_import_keeps_every_note_of_no_length)
{
    // a generator, a Sampler, a Layer: each with a step (length 0) and a note of real length
    FlpBuilder b (96);
    b.ascii (0xC7, "21.2.3.4004");
    b.u8 (0x40); b.u16 (0);
    b.u8 (0x15); b.u8 (2);
    b.u8 (0x40); b.u16 (1);
    b.u8 (0x15); b.u8 (0);
    b.u8 (0x40); b.u16 (2);
    b.u8 (0x15); b.u8 (3);
    b.u8 (0x41); b.u16 (1);
    std::vector<std::uint8_t> notes;
    for (const auto& r : { noteRecord (0, 0, 0, 60, 100), noteRecord (96, 0, 48, 60, 100), noteRecord (0, 1, 0, 60, 100),
                           noteRecord (96, 1, 48, 62, 100), noteRecord (0, 2, 0, 60, 100) })
        notes.insert (notes.end(), r.begin(), r.end());
    b.data (0xE0, notes);

    const auto song = lynx::importFlp (flp::parseProject (b.bytes));
    CHECK (! song.patterns.empty());
    if (song.patterns.empty())
        return;
    int noLength = 0, ordinary = 0;
    for (const auto& n : song.patterns[0].notes)
    {
        CHECK (n.length > 0); // (the editors still see one step)
        (lynx::nolength::is (n) ? noLength : ordinary) += 1;
        if (lynx::nolength::is (n))
            CHECK (n.length == lynx::ticksPerStep);
    }
    CHECK (noLength == 3 && ordinary == 2);
}

TEST (fp190tc_play_rule_by_channel_kind)
{
    using lynx::nolength::Rule;
    using lynx::nolength::ruleFor;
    CHECK (ruleFor (nullptr) == Rule::untilNextNote);
    const auto gen = fp190tc::generatorChannel();
    CHECK (ruleFor (&gen) == Rule::untilNextNote);
    const auto smp = fp190tc::samplerChannel();
    CHECK (ruleFor (&smp) == Rule::noOff);
    const auto flSmp = fp190tc::samplerChannel (true);
    CHECK (ruleFor (&flSmp) == Rule::noOff);
    auto clip = fp190tc::samplerChannel();
    clip.instrument = lynx::InstrumentKind::audioClip;
    CHECK (ruleFor (&clip) == Rule::noOff);
    // FL generators LYNX plays on its sampler keep FL's generator rule (round 190oz's held steps there stay as they were)
    auto slicex = fp190tc::samplerChannel();
    slicex.sampler.flVelocityLaw = true;
    CHECK (ruleFor (&slicex) == Rule::untilNextNote);
    auto dwave = fp190tc::samplerChannel();
    dwave.flOrigin.plugin = "DirectWave";
    CHECK (ruleFor (&dwave) == Rule::untilNextNote);
    lynx::ChannelDef layer;
    layer.instrument = lynx::InstrumentKind::layer;
    CHECK (ruleFor (&layer) == Rule::oneStep);
}

TEST (fp190tc_scheduler_sampler_step_gets_no_off)
{
    // channel 0 a generator, 1 a Sampler, 2 a Layer; a step on each at 0 and the next note of each channel a beat later
    const std::vector<lynx::ChannelDef> channels { fp190tc::generatorChannel(), fp190tc::samplerChannel (true),
                                                   [] { lynx::ChannelDef c; c.instrument = lynx::InstrumentKind::layer; return c; }() };
    lynx::Pattern p;
    for (int ch = 0; ch < 3; ++ch)
    {
        p.notes.push_back (fp190tc::step (ch, 0));
        auto next = fp190tc::step (ch, 4 * lynx::ticksPerStep, 67);
        next.held = false;
        p.notes.push_back (next);
    }
    p.sortNotes();
    const auto tps = lynx::ticksPerSample (120.0, 48000.0);
    lynx::EventBuffer ev;
    lynx::schedulePatternLoop (p, p.effectiveLength (lynx::Meter (4, 4)), 0.0, 48000, tps, ev, 0.0f, &channels);
    auto counts = fp190tc::countByChannel (ev);
    CHECK (counts[0].on == 2 && counts[0].off == 1 && counts[0].firstLength == -1.0f); // generator: the step has no "off" of its own
    CHECK (counts[1].on == 2 && counts[1].off == 1 && counts[1].firstLength == lynx::noOffLength); // Sampler: none at all
    CHECK (counts[2].on == 2 && counts[2].off == 2 && counts[2].firstLength > 0.0f); // Layer: one step, then the next note

    // ScheduledNotes: the channel's next note ends the generator's step, never the Sampler's
    lynx::ScheduledNotes sounding;
    sounding.process (ev, 48000, tps);
    int offs0 = 0, offs1 = 0, offs1Key60 = 0;
    for (const auto& e : ev)
        if (e.type == lynx::NoteEvent::Type::off)
        {
            offs0 += e.channel == 0 && e.key == 60;
            offs1 += e.channel == 1;
            offs1Key60 += e.channel == 1 && e.key == 60;
        }
    CHECK (offs0 == 1);       // the generator's step ended at its channel's next note
    CHECK (offs1Key60 == 0);  // the Sampler's step: never
    CHECK (offs1 == 1);       // (the Sampler's ordinary note ends)
    CHECK (sounding.heldSteps() == 0 && sounding.sounding() == 0);
    // the Sampler's step got an id of its own
    bool idGiven = false;
    for (const auto& e : ev)
        idGiven = idGiven || (e.type == lynx::NoteEvent::Type::on && e.channel == 1 && e.key == 60 && e.noteId != 0);
    CHECK (idGiven);
}

TEST (fp190tc_song_clips_play_the_rule_too)
{
    auto s = lynx::Song::makeDefault();
    s.channels = { fp190tc::samplerChannel (true), fp190tc::generatorChannel() };
    s.patterns.resize (1);
    s.patterns[0].notes = { fp190tc::step (0, 0), fp190tc::step (1, 0) };
    lynx::Clip clip;
    clip.pattern = 0, clip.track = 0, clip.start = 0, clip.length = 2 * lynx::ticksPerStep; // the clip ends after two steps
    s.playlist = { clip };
    const auto tps = lynx::ticksPerSample (120.0, 48000.0);
    lynx::EventBuffer ev;
    lynx::scheduleSong (s, 0.0, 12000, tps, ev, false, nullptr, false); // (the two steps of the clip, no wrap)
    auto counts = fp190tc::countByChannel (ev);
    CHECK (counts[0].on == 1 && counts[0].off == 0 && counts[0].firstLength == lynx::noOffLength);
    CHECK (counts[1].on == 1 && counts[1].off == 0 && counts[1].firstLength == -1.0f);
    // a step that starts before the clip's offset has nothing left (FL: length 0), on either channel
    s.playlist[0].offset = lynx::ticksPerStep / 2;
    s.patterns[0].notes = { fp190tc::step (0, 0), fp190tc::step (1, 0) };
    s.playTruncatedNotes = true;
    lynx::EventBuffer cut;
    lynx::scheduleSong (s, 0.0, 12000, tps, cut, false, nullptr, false);
    auto counts2 = fp190tc::countByChannel (cut);
    CHECK (counts2[0].on == 0 && counts2[1].on == 0);
}

TEST (fp190tc_discard_lengths_makes_notes_of_no_length)
{
    lynx::Note n;
    n.start = 10, n.length = 3 * lynx::ticksPerStep, n.key = 64, n.velocity = 0.5f;
    CHECK (! lynx::nolength::is (n));
    CHECK (lynx::nolength::make (n));
    CHECK (lynx::nolength::is (n) && n.start == 10 && n.key == 64 && n.velocity == 0.5f && n.length == lynx::ticksPerStep && n.heldStep());
    CHECK (! lynx::nolength::make (n)); // already
    lynx::Note slide;
    slide.slide = true, slide.length = 2 * lynx::ticksPerStep;
    CHECK (lynx::nolength::make (slide) && lynx::stepslide::is (slide) && lynx::nolength::is (slide) && slide.length == 1);
    // given a length again it is an ordinary note
    n.length = 2 * lynx::ticksPerStep;
    CHECK (! lynx::nolength::is (n));
    // the key map: Shift+D is FL's Discard lengths, Shrink to grid stays with no key
    const auto* discard = lynx::keys::findAction ("pianoRoll.discardLengths");
    const auto* shrink = lynx::keys::findAction ("pianoRoll.shrinkToGrid");
    CHECK (discard != nullptr && shrink != nullptr);
    if (discard != nullptr && shrink != nullptr)
    {
        CHECK (discard->defaults.size() == 1 && shrink->defaults.empty());
        if (! discard->defaults.empty())
            CHECK (discard->defaults[0].key == 'D' && discard->defaults[0].mods == lynx::keys::shift);
    }
}

TEST (fp190tc_flp_round_trip_keeps_sampler_steps)
{
    auto s = lynx::Song::makeDefault();
    auto c = fp190tc::samplerChannel (true);
    s.channels = { c, fp190tc::generatorChannel() };
    s.patterns.resize (1);
    auto plain = fp190tc::step (0, 8 * lynx::ticksPerStep, 64);
    plain.held = false;
    plain.length = 2 * lynx::ticksPerStep;
    s.patterns[0].notes = { fp190tc::step (0, 0), fp190tc::step (1, 0), plain };
    lynx::Clip clip;
    clip.length = 16 * lynx::ticksPerStep;
    s.playlist = { clip };
    lynx::flpexport::Options options;
    lynx::flpexport::Report report;
    const auto p = flp::parseProject (lynx::flpexport::exportFlp (s, options, report));
    int zero = 0, real = 0;
    for (const auto& pat : p.patterns)
        for (const auto& n : pat.notes)
            (n.length == 0 ? zero : real) += 1;
    CHECK (zero == 2 && real == 1);
    lynx::FlpImportOptions o;
    o.fileExists = [] (const std::string&) { return true; };
    const auto back = lynx::importFlp (p, o);
    int noLength = 0;
    for (const auto& pat : back.patterns)
        for (const auto& n : pat.notes)
            noLength += lynx::nolength::is (n) ? 1 : 0;
    CHECK (noLength == 2);
}

// FL 2026 /R render check (optional): LYNX_ART190TC = a folder; writes the .flp files of the cases FL renders (flparity1_190tc
// s/flr-art.sh) — a Sampler with its volume envelope on (Release 50 ms) unless named "oneshot"; tone.wav beside them
// (LYNX_ART190TC_WIN = the same folder as Windows sees it)
TEST (fp190tc_art_projects_for_fl_renders)
{
    const char* dir = std::getenv ("LYNX_ART190TC");
    if (dir == nullptr)
        return;
    const char* win = std::getenv ("LYNX_ART190TC_WIN");
    const auto bar = 16 * lynx::ticksPerStep;
    auto base = [&] (float release) {
        auto s = lynx::Song::makeDefault();
        auto ch = fp190tc::samplerChannel();
        ch.name = "Tone";
        ch.samplePath = win != nullptr ? std::string (win) + "\\tone.wav" : std::string (dir) + "/tone.wav";
        ch.sampler.release = release;
        auto other = fp190tc::samplerChannel();
        other.name = "Other";
        other.samplePath = ch.samplePath;
        other.volume = 0.0f; // (only extends the song: silent)
        s.channels = { ch, other };
        s.patterns.resize (2);
        s.playlist.clear();
        return s;
    };
    auto clipOf = [] (int pattern, std::int64_t start, std::int64_t length, int track = 0) {
        lynx::Clip c;
        c.pattern = pattern, c.track = track, c.start = start, c.length = length;
        return c;
    };
    auto extendTo = [&] (lynx::Song& s, std::int64_t end) { // pattern 2: one silent note on "Other" at the end
        auto n = fp190tc::step (1, 0, 40);
        n.held = false;
        s.patterns[1].notes = { n };
        s.playlist.push_back (clipOf (1, end - bar, bar, 1));
    };
    auto write = [&] (const lynx::Song& s, const std::string& name) {
        lynx::flpexport::Options options;
        lynx::flpexport::Report report;
        const auto bytes = lynx::flpexport::exportFlp (s, options, report);
        std::ofstream out (std::string (dir) + "/" + name + ".flp", std::ios::binary);
        out.write ((const char*) bytes.data(), (std::streamsize) bytes.size());
    };
    using fp190tc::step;
    {
        auto s = base (0.05f); // the same key twice
        s.patterns[0].notes = { step (0, 0), step (0, 8 * lynx::ticksPerStep) };
        s.playlist.push_back (clipOf (0, 0, bar));
        extendTo (s, 3 * bar);
        write (s, "a1-samekey");
    }
    {
        auto s = base (0.05f); // two keys
        s.patterns[0].notes = { step (0, 0), step (0, 8 * lynx::ticksPerStep, 67) };
        s.playlist.push_back (clipOf (0, 0, bar));
        extendTo (s, 3 * bar);
        write (s, "a2-twokeys");
    }
    {
        auto s = base (0.05f); // a step, then an ordinary note of another key
        auto note = step (0, 8 * lynx::ticksPerStep, 67);
        note.held = false, note.length = 2 * lynx::ticksPerStep;
        s.patterns[0].notes = { step (0, 0), note };
        s.playlist.push_back (clipOf (0, 0, bar));
        extendTo (s, 3 * bar);
        write (s, "a3-step-then-note");
    }
    {
        auto s = base (0.05f); // a looping pattern: three clips of one bar in a row
        s.patterns[0].notes = { step (0, 0) };
        s.patterns[0].lengthTicks = bar;
        for (int k = 0; k < 3; ++k)
            s.playlist.push_back (clipOf (0, k * bar, bar));
        extendTo (s, 5 * bar);
        write (s, "a4-loop");
    }
    {
        auto s = base (0.05f); // the clip ends two steps after the step
        s.patterns[0].notes = { step (0, 0) };
        s.patterns[0].lengthTicks = bar;
        s.playlist.push_back (clipOf (0, 0, 2 * lynx::ticksPerStep));
        extendTo (s, 3 * bar);
        write (s, "a5-clipend");
    }
    {
        auto s = base (0.0f); // a one-shot: two keys
        s.patterns[0].notes = { step (0, 0), step (0, 8 * lynx::ticksPerStep, 67) };
        s.playlist.push_back (clipOf (0, 0, bar));
        extendTo (s, 3 * bar);
        write (s, "a6-oneshot");
    }
    {
        auto s = base (0.05f); // the step's own key again as an ordinary note
        auto note = step (0, 8 * lynx::ticksPerStep, 60);
        note.held = false, note.length = 2 * lynx::ticksPerStep;
        s.patterns[0].notes = { step (0, 0), note };
        s.playlist.push_back (clipOf (0, 0, bar));
        extendTo (s, 3 * bar);
        write (s, "a7-samekey-note");
    }
}

// FL's track menu "Show ghost notes" off is kept on each pattern clip (.flp 0xE9 +0x24 = 1, round 190tc fl/g-off.flp), and a
// renamed mixer slot's name (0xCB after the slot's plugin record, "1 Fruity Parametric EQ 2" in Thief): both go through
// an .flp export and import
TEST (fp190tc_flp_clip_ghosts_and_slot_names_round_trip)
{
    auto s = lynx::Song::makeDefault();
    s.patterns.resize (2);
    s.patterns[0].notes = { fp190tc::step (0, 0) };
    s.patterns[1].notes = { fp190tc::step (0, 4 * lynx::ticksPerStep, 62) };
    lynx::Clip a;
    a.pattern = 0, a.track = 0, a.length = 16 * lynx::ticksPerStep;
    auto b = a;
    b.pattern = 1, b.track = 1, b.ghostsHidden = true;
    s.playlist = { a, b };
    s.mixer.resize (std::max<std::size_t> (s.mixer.size(), 2));
    s.mixer[1].effects = { lynx::makeEffectSlot (lynx::EffectKind::fruitySoftClipper) };
    s.mixer[1].effects[0].title = "1 My EQ";
    s.mixer[1].effects[0].look = 1; // (a Master look's slot goes to FL as FL's own plugin)
    lynx::flpexport::Options options;
    lynx::flpexport::Report report;
    const auto p = flp::parseProject (lynx::flpexport::exportFlp (s, options, report));
    int hidden = 0, shown = 0;
    for (const auto& arr : p.arrangements)
        for (const auto& item : arr.items)
            (item.ghostsHidden ? hidden : shown) += item.kind == flp::PlaylistItem::Kind::pattern ? 1 : 0;
    CHECK (hidden == 1 && shown == 1);
    bool named = false;
    for (const auto& m : p.mixer)
        for (const auto& slot : m.slots)
            named = named || slot.name == "1 My EQ";
    CHECK (named);
    lynx::FlpImportOptions o;
    const auto back = lynx::importFlp (p, o);
    int backHidden = 0;
    for (const auto& c : back.playlist)
        backHidden += c.ghostsHidden ? 1 : 0;
    CHECK (backHidden == 1);
    bool titled = false;
    for (const auto& m : back.mixer)
        for (const auto& fx : m.effects)
            titled = titled || fx.title == "1 My EQ";
    CHECK (titled);
    // a hidden clip gives no ghosts
    CHECK (lynx::polish::clipGhostNotes (back, 0, 0).empty());
}
