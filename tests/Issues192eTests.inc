// Round 192e (reported issues for 0.1.36)

#include "core/ActionSearch.h"
#include "core/AraBeat.h"
#include "core/ExtrasDefaults.h"
#include "core/KeyMap.h"
#include "core/MiddleLine.h"
#include "core/MixerRows.h"
#include "core/NoLength.h"
#include "core/NativeEngines.h"
#include "core/PlaylistTrackOps.h"
#include "core/SoundFont.h"
#include "core/StretchGrip.h"

// Issue #556: the ARA heartbeat keeps out of the plugins while their GUI thread may wait for the message thread
TEST (issue556_ara_heartbeat_gate)
{
    using lynx::ara::BeatGate;
    BeatGate gate;
    // no editor: every beat calls
    CHECK (gate.open (0, false, false, 0.0) && gate.open (0, false, false, 100.0));
    CHECK (gate.open (0, true, false, 200.0)); // (a mouse button elsewhere)
    // an editor opens and changes its size: held until it has settled
    CHECK (! gate.open (7, false, false, 300.0) && ! gate.open (7, false, false, 1000.0));
    CHECK (! gate.open (8, false, false, 1100.0));
    CHECK (! gate.open (8, false, false, 1100.0 + BeatGate::settleMs - 1.0));
    CHECK (gate.open (8, false, false, 1100.0 + BeatGate::settleMs));
    // the mouse in the editor's window
    CHECK (! gate.open (8, true, false, 5000.0) && ! gate.open (8, true, false, 60000.0) && gate.open (8, false, false, 60100.0));
    // a request for the message thread: served first, but a source that is always busy does not stop the beat for good
    CHECK (! gate.open (8, false, true, 70000.0) && gate.open (8, false, false, 70100.0));
    CHECK (! gate.open (8, false, true, 71000.0) && ! gate.open (8, false, true, 71000.0 + BeatGate::waitMs - 1.0));
    CHECK (gate.open (8, false, true, 71000.0 + BeatGate::waitMs));
    CHECK (! gate.open (8, false, true, 71000.0 + BeatGate::waitMs + 100.0)); // (and is waited for again)
    // closing it counts as a change too
    CHECK (! gate.open (0, false, false, 80000.0) && gate.open (0, false, false, 80000.0 + BeatGate::settleMs));
}

// Issue #551: Shift + a letter plays no note, so its shortcut works with the typing keyboard on (LYNX starts with it on);
// Shift+D (Discard lengths) and twelve more did nothing then
TEST (issue551_shift_letters_with_the_typing_keyboard)
{
    using namespace lynx::keys;
    const KeyMap map;
    CHECK (map.find ({ 'D', shift }, Context::pianoRoll, true) == "pianoRoll.discardLengths");
    for (const auto& a : actions())
        for (const auto& c : a.defaults)
            if (c.isPrintable() && c.mods == shift)
            {
                CHECK (! KeyMap::playsNote (c, true));
                const auto off = map.find (c, a.context, false), on = map.find (c, a.context, true);
                if (off != on)
                    std::printf ("%s: \"%s\" with the typing keyboard on\n", toString (c).c_str(), on.c_str());
                CHECK (off == on);
            }
    // a key the user bound too
    KeyMap own;
    own.setChords ("edit.undo", { { 'J', shift } });
    CHECK (own.find ({ 'J', shift }, Context::pianoRoll, true) == "edit.undo");
    // plain letters stay the typing keyboard's
    CHECK (map.find ({ 'D', none }, Context::pianoRoll, true).empty() && map.find ({ 'P', none }, Context::pianoRoll, true).empty());
}

// Issue #551, the second half: FL's Discard lengths gives the notes the snap's length, and none only with the snap off
TEST (issue551_discard_lengths_law)
{
    using namespace lynx;
    Note a;
    a.length = 3 * ticksPerStep;
    CHECK (nolength::discard (a, ticksPerStep) && a.length == ticksPerStep && ! nolength::is (a));
    CHECK (nolength::discard (a, ppq / 3) && a.length == ppq / 3 && ! nolength::discard (a, ppq / 3)); // (a shorter note grows)
    CHECK (nolength::discard (a, 1) && nolength::is (a) && ! nolength::discard (a, 1));
    CHECK (nolength::discard (a, ticksPerStep) && ! nolength::is (a) && a.length == ticksPerStep); // (a pill gets it too)
}

// Issue #547: a slide note moves the notes of its own colour only (FL, REA_rodada190pi §2), and to its pitch, not past it.
// LYNX Synth, LYNX Soundfont and Slicex took the other colours along; Helix, Braid and LYNX Soundfont counted the note's
// cents twice; and in every engine a note with 50 cents of fine pitch or more was taken for its neighbour key's.
namespace issues192e
{
// how strong the pitch `cents` from key 60 is late in the clip, after the slide
double levelAt (const std::vector<float>& x, double cents)
{
    using namespace flparity190pi;
    return tone (x, 440.0 * std::exp2 ((60 - 69 + cents / 100.0) / 12.0), 220 * tick, 380 * tick);
}
// the strongest pitch within a semitone of `cents` (from key 60)
double pitchNear (const std::vector<float>& x, double cents)
{
    double best = 0.0, at = -1.0e9;
    for (int c = -100; c <= 100; c += 4)
        if (const auto t = levelAt (x, cents + c); t > best)
            best = t, at = cents + c;
    return at;
}
} // namespace issues192e

TEST (issue547_a_slide_note_moves_its_own_colour_to_its_own_pitch)
{
    using namespace lynx;
    using namespace issues192e;
    using flparity190pi::note;
    using flparity190pi::render;
    const auto with = [] (Note n, int colour, float fine = 0.0f) { n.colour = colour, n.finePitch = fine; return n; };
    const auto folder = std::filesystem::temp_directory_path() / ("lynx-192e-sf-" + processTempTag());
    std::filesystem::create_directories (folder);
    const auto font = (folder / "font.sf2").string();
    {
        const auto bytes = sf::makeTestFont ({ { "Tone", 0, 0 } }, 1);
        std::ofstream out (font, std::ios::binary);
        out.write ((const char*) bytes.data(), (std::streamsize) bytes.size());
    }
    const auto keep = sf::FontLibrary::instance().getNow (font);
    for (const auto kind : { InstrumentKind::synth, InstrumentKind::soundfont, InstrumentKind::tetra, InstrumentKind::helix, InstrumentKind::braid,
                             InstrumentKind::pocketSuperSaw, InstrumentKind::sytrus, InstrumentKind::harmless, InstrumentKind::gms, InstrumentKind::dx10 })
    {
        ChannelDef c;
        if (const auto made = natives::makeChannel (kind, {}))
            c = *made;
        c.instrument = kind;
        if (kind == InstrumentKind::synth)
            c.synth.osc[0].wave = Waveform::sine;
        if (kind == InstrumentKind::soundfont)
            c.samplePath = font;
        const auto check = [&] (const char* what, const std::vector<Note>& notes, float fineTune, double slid, double other) {
            c.misc.fineTune = fineTune;
            const auto out = render (c, notes).l;
            const auto a = pitchNear (out, slid), b = pitchNear (out, other);
            const auto la = levelAt (out, a), lb = levelAt (out, b);
            const auto ok = std::abs (a - slid) <= 8.0 && std::abs (b - other) <= 8.0 && la > 1.0e-4 && lb > 1.0e-4 && la < 50.0 * lb && lb < 50.0 * la;
            if (! ok)
                std::printf ("  #547 kind %d, %s: slid note %+.0f c (level %.5f, should be %+.0f), other colour %+.0f c (%.5f, %+.0f)\n", (int) kind, what, a, la, slid, b, lb, other);
            CHECK (ok);
        };
        check ("two colours", { with (note (0, 384, 60, 0.8f), 0), with (note (0, 384, 76, 0.8f), 1), with (note (96, 96, 67, 0.8f, true), 0) }, 0.0f, 700.0, 1600.0);
        check ("fine pitch 60", { with (note (0, 384, 60, 0.8f), 0, 60.0f), with (note (0, 384, 76, 0.8f), 1), with (note (96, 96, 67, 0.8f, true), 0) }, 0.0f, 700.0, 1600.0);
        // one note alone, detuned as its slide note and its channel: it ends at the slide note's pitch
        check ("alone, 20 + 30 cents", { with (note (0, 384, 60, 0.8f), 0, 20.0f), with (note (96, 96, 67, 0.8f, true), 0, 20.0f) }, 30.0f, 750.0, 750.0);
    }
    std::filesystem::remove_all (folder);
}

// Issue #294: the Master and return rows show something whenever their switch is on (the choice of rows is the user's, saved
// for every song: the Master hidden in a song with returns left nothing in a song without)
TEST (issue294_mixer_rows_are_never_empty)
{
    using namespace lynx;
    const auto master = mixerrows::masterShown, returns = mixerrows::returnsShown;
    Song song;
    song.mixer.resize (6);
    mixerrows::returnsShown = true;
    mixerrows::masterShown = false;
    CHECK (mixerrows::rows (song).empty());
    CHECK (mixerrows::shownRows (song) == std::vector<int> ({ 0 }));
    song.mixer[4].liveReturn = true;
    CHECK (mixerrows::shownRows (song) == std::vector<int> ({ 4 })); // (the user's choice stays where it shows something)
    mixerrows::masterShown = true;
    CHECK (mixerrows::shownRows (song) == std::vector<int> ({ 4, 0 }));
    mixerrows::masterShown = master;
    mixerrows::returnsShown = returns;
}

// Issue #296: the held full hint has a key of its own that nothing else uses and the typing keyboard leaves alone
TEST (issue296_full_hint_key)
{
    using namespace lynx::keys;
    KeyMap map;
    const Chord key { f1, shift };
    for (const auto context : { Context::global, Context::playlist, Context::pianoRoll, Context::mixer, Context::channelRack, Context::browser })
        for (const auto piano : { false, true })
            CHECK (map.find (key, context, piano) == "help.fullHint");
    int users = 0;
    for (const auto& a : actions())
        for (const auto& c : map.chordsFor (a.id))
            users += c == key ? 1 : 0;
    CHECK (users == 1);
}

// Issue #291: a stretch around the song position keeps the audio there, whichever side is dragged and wherever the clip starts
TEST (issue291_stretch_around_the_song_position)
{
    using namespace lynx;
    const auto make = [] (std::int64_t start, std::int64_t length, std::int64_t offset, float fraction) {
        Song song;
        song.channels.resize (1);
        song.playlist.clear();
        Clip c;
        c.kind = ClipKind::audio;
        c.channel = 0;
        c.start = start;
        c.length = length;
        c.offset = offset;
        c.offsetFraction = fraction;
        song.playlist.push_back (c);
        return song;
    };
    // the tick of the unstretched audio heard at song tick `tick`
    const auto audioAt = [] (const Clip& c, double tick) { return ((double) c.offset + (double) c.offsetFraction + tick - (double) c.start) / c.stretch; };
    for (const auto start : { std::int64_t (0), std::int64_t (777), std::int64_t (4 * ppq) })
        for (const auto offset : { std::int64_t (0), std::int64_t (333) })
            for (const auto ratio : { 0.013, 0.37, 0.75, 1.0, 1.0001, 1.5, 3.7, 90.0 })
                for (const auto part : { 0.001, 0.3, 0.5, 0.97 })
                {
                    auto song = make (start, 16 * ppq + 5, offset, 0.25f);
                    const auto before = song.playlist.vec();
                    const auto anchor = (double) start + part * (double) before[0].length;
                    pltracks::stretchAudioClipAround (song, before, 0, anchor, ratio, true);
                    const auto& c = song.playlist[0];
                    CHECK (std::abs (audioAt (c, anchor) - audioAt (before[0], anchor)) * c.stretch < 0.002);
                    CHECK (c.start >= 0 && c.length >= 1 && std::abs (c.stretch - ratio) < 1e-9);
                    // the end is where the stretch puts it
                    const auto end = anchor + ((double) (start + before[0].length) - anchor) * ratio;
                    CHECK (std::abs ((double) (c.start + c.length) - end) <= 1.0);
                    if (ratio == 1.0)
                        CHECK (c.start == start && c.length == before[0].length && c.offset == offset);
                }
    // the law: the grabbed point goes where it is dropped, on either side; never through the pin
    CHECK (std::abs (stretchgrip::ratioAround (12.0 * ppq, 16.0 * ppq, 15.0 * ppq) - 0.75) < 1e-12);
    CHECK (std::abs (stretchgrip::ratioAround (12.0 * ppq, 8.0 * ppq, 9.0 * ppq) - 0.75) < 1e-12);
    CHECK (stretchgrip::ratioAround (1000.0, 2000.0, 500.0) == 0.0 && stretchgrip::ratioAround (1000.0, 1000.0, 1200.0) == 0.0);
    CHECK (stretchgrip::ratioAround (0.0, 10.0, 1.0e9, 50.0) == 2.0); // (the clip stretch's own limit)
    CHECK (stretchgrip::ratioForSteps (1000.0, 3000.0, 240.0, 1.0) > 1.0 && stretchgrip::ratioForSteps (1000.0, 500.0, 240.0, 1.0) > 1.0);
    CHECK (! stretchgrip::inside (100, 50, 100.0) && stretchgrip::inside (100, 50, 101.0) && ! stretchgrip::inside (100, 50, 150.0));
    // off by default, and found by the words people use for it
    CHECK (! stretchgrip::fromSongPosition && ! extras::defaultOn ("playlist.stretchFromPosition"));
    for (const auto* text : { "Stretch from the song position on/off", "Stretch from the song position (LYNX)" })
        CHECK (actionsearch::synonymsFor (text).find ("anchor") != std::string::npos && actionsearch::synonymsFor (text).find ("pin") != std::string::npos);
    const auto* action = keys::findAction ("playlist.stretchFromPosition");
    CHECK (action != nullptr && keys::KeyMap().chordsFor ("playlist.stretchFromPosition").empty());
}

// Issue #277: the middle line over audio clips is FL's until the samples show
TEST (issue277_middle_line)
{
    using namespace lynx;
    CHECK (middleline::law() == middleline::Law::soft && extras::defaultOn ("playlist.softMiddleLine") && ! extras::flExactOn ("playlist.softMiddleLine"));
    for (const auto law : { middleline::Law::asInFl, middleline::Law::soft })
        CHECK (middleline::look (law, false).line == 1.0f && middleline::look (law, false).wave == 1.0f);
    CHECK (middleline::look (middleline::Law::asInFl, true).line == 1.0f && middleline::look (middleline::Law::soft, true).line < 0.5f
           && middleline::look (middleline::Law::soft, true).wave > 1.0f);
    CHECK (middleline::look (middleline::Law::off, false).line == 0.0f && middleline::look (middleline::Law::off, true).line == 0.0f);
    for (const auto law : { middleline::Law::asInFl, middleline::Law::soft, middleline::Law::off })
    {
        middleline::set (law);
        CHECK (middleline::law() == law);
    }
    middleline::set (middleline::Law::soft);
}

// Issue #558: FL's Ctrl+B. The copy starts where the last note / clip ends; with a time selection its length is the distance
TEST (issue558_duplicate_after_the_selection)
{
    using namespace lynx;
    namespace ne = noteedit;
    const auto step = (std::int64_t) ticksPerStep;
    const auto note = [] (std::int64_t start, std::int64_t length, int key) {
        Note n;
        n.start = start, n.length = length, n.key = key;
        return n;
    };
    const auto starts = [] (const Pattern& p, const std::vector<int>& added) {
        std::vector<std::int64_t> out;
        for (auto i : added)
            out.push_back (p.notes[(std::size_t) i].start);
        return out;
    };
    using Ticks = std::vector<std::int64_t>;

    // FL 2026 live: C5 on step 1 and D5 on step 7 -> the copies on steps 8 and 14, then 15 and 21
    Pattern p;
    p.notes = { note (0, step, 60), note (6 * step, step, 62) };
    auto added = ne::duplicateAfter (p, { 0, 1 });
    CHECK ((starts (p, added) == Ticks { 7 * step, 13 * step }));
    added = ne::duplicateAfter (p, added);
    CHECK ((starts (p, added) == Ticks { 14 * step, 20 * step }));

    // not at a bar and not on the grid: to the tick (FL's ticks 120..168 and 240..271 -> 271 and 391, here ten times as fine)
    Pattern q;
    q.notes = { note (1200, 480, 60), note (2400, 310, 64) };
    added = ne::duplicateAfter (q, { 0, 1 });
    CHECK ((starts (q, added) == Ticks { 2710, 3910 }));

    // Channel rack steps have no length: the last one counts as a step
    Pattern r;
    for (auto at : { 0, 2, 4, 6 })
    {
        auto n = note (at * step, step, 60);
        n.held = true;
        r.notes.push_back (n);
    }
    added = ne::duplicateAfter (r, { 0, 1, 2, 3 });
    CHECK ((starts (r, added) == Ticks { 7 * step, 9 * step, 11 * step, 13 * step }) && nolength::is (r.notes[(std::size_t) added[3]]));
    CHECK (ne::duplicateAfter (r, {}).empty() && ne::duplicateBy (r, { 0 }, 0).empty());

    // a time selection takes the notes it touches, and a note anywhere moves by its length
    Pattern t;
    t.notes = { note (0, step, 60), note (2 * step, 4 * step, 64), note (8 * step, step, 62) };
    CHECK ((ne::notesInTime (t.notes, { 0, 1, 2 }, 4 * step, 8 * step) == std::vector<int> { 1 }));
    CHECK ((ne::notesInTime (t.notes, { 0, 2 }, 0, 9 * step) == std::vector<int> { 0, 2 }) && ne::notesInTime (t.notes, { 0 }, step, 2 * step).empty());
    CHECK ((starts (t, ne::duplicateBy (t, { 0, 2 }, 8 * step)) == Ticks { 8 * step, 16 * step }));

    // every copy over a note of its key (FL 2026 live, twice on steps and once inside a long note): one step further, once
    const auto moved = [&] (std::vector<Note> notes, std::vector<int> which, std::int64_t by) {
        Pattern h;
        h.notes = notes;
        return starts (h, ne::duplicateBy (h, which, by));
    };
    CHECK ((moved ({ note (18 * step, step, 60), note (26 * step, step, 60) }, { 0 }, 8 * step) == Ticks { 27 * step }));
    CHECK ((moved ({ note (3000, 2000, 64) }, { 0 }, 1920) == Ticks { 4920 + step }));
    CHECK ((moved ({ note (0, step, 60), note (8 * step, step, 60), note (9 * step, step, 60) }, { 0 }, 8 * step) == Ticks { 9 * step })); // (not again)
    // ...but not when a copy stays in sight, on another key or channel, or right beside a note
    CHECK ((moved ({ note (0, step, 60), note (step, step, 62), note (8 * step, step, 60) }, { 0, 1 }, 8 * step) == Ticks { 8 * step, 9 * step }));
    CHECK ((moved ({ note (0, step, 60), note (8 * step, step, 61), note (7 * step, step, 60), note (9 * step, step, 60) }, { 0 }, 8 * step) == Ticks { 8 * step }));
    auto elsewhere = note (8 * step, step, 60);
    elsewhere.channel = 3;
    CHECK ((moved ({ note (0, step, 60), elsewhere }, { 0 }, 8 * step) == Ticks { 8 * step }));

    // the Playlist's clips: the same, without the step
    std::vector<Clip> clips { { 0, 0, 0, 9 * step, 0 }, { 1, 1, 64 * step, 9 * step, 0 } };
    auto copies = ne::duplicateAfter (clips, { 0 });
    CHECK (copies.size() == 1 && clips.back().start == 9 * step && clips.back().track == 0);
    copies = ne::duplicateAfter (clips, copies);
    CHECK (copies.size() == 1 && clips.back().start == 18 * step);
    CHECK (ne::duplicateAfter (clips, {}).empty());
    clips = { { 0, 0, 0, 9 * step, 0 }, { 0, 0, 9 * step, 9 * step, 0 } };
    CHECK (ne::duplicateAfter (clips, { 0 }).size() == 1 && clips.back().start == 9 * step);
}
