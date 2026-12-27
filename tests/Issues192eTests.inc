// Round 192e (reported issues for 0.1.36)

#include "core/ActionSearch.h"
#include "core/AraBeat.h"
#include "core/ExtrasDefaults.h"
#include "core/KeyMap.h"
#include "core/MiddleLine.h"
#include "core/MixerRows.h"
#include "core/NoLength.h"
#include "core/NativeEngines.h"
#include "core/PatternRange.h"
#include "core/PlaylistTrackOps.h"
#include "core/Recorder.h"
#include "core/RenderAhead.h"
#include "core/RulerGestures.h"
#include "core/Scheduler.h"
#include "core/TransportEdit.h"
#include "core/SoundFont.h"
#include "core/StretchGrip.h"
#include "core/TempoMap.h"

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

// Issue #547, its second finding (JalvinGaming): with the channel's pitch up, a slide ended below its note, "at what the pitch
// would be with the pitch at 0". A slide note goes to its key plus the channel's pitch as it stands there: the PITCH knob,
// also when an automation clip or a linked controller moves it, the project's main pitch, and the pitch wheel. The automated
// knob and the wheel were left out in the Sampler and in every instrument whose sounding notes follow the knob.
TEST (issue547_a_slide_note_ends_at_its_key_plus_the_channels_pitch)
{
    using namespace lynx;
    using flparity190pi::note;
    using flparity190pi::rate;
    using flparity190pi::tick;
    const auto folder = std::filesystem::temp_directory_path() / ("lynx-192e-pitch-" + processTempTag());
    std::filesystem::create_directories (folder);
    const auto font = (folder / "font.sf2").string();
    {
        const auto bytes = sf::makeTestFont ({ { "Tone", 0, 0 } }, 1);
        std::ofstream out (font, std::ios::binary);
        out.write ((const char*) bytes.data(), (std::streamsize) bytes.size());
    }
    const auto keep = sf::FontLibrary::instance().getNow (font);
    auto tone = std::make_shared<SampleData>(); // (C5, 4 s)
    tone->sampleRate = rate;
    for (int i = 0; i < (int) (4.0 * rate); ++i)
        tone->left.push_back (0.4f * (float) std::sin (6.283185307179586 * 440.0 * std::exp2 (-9.0 / 12.0) * i / rate));
    tone->right = tone->left;

    // link: a controller linked to the knob, which writes the song's own value (AudioEngine::applyTargetValues)
    enum class By { knob, automation, link, wheel, mainPitch, mainAutomation };
    static constexpr const char* names[] = { "knob", "automation", "link", "wheel", "main pitch", "main pitch automation" };
    // the pitch is `before` cents when the note starts and `pitch` from tick `turn` on (the slide: ticks 96 to 192)
    const auto play = [&] (ChannelDef c, const std::vector<Note>& notes, By by, float before, float pitch, int turn) {
        auto s = Song::makeDefault();
        s.bpm = 120.0;
        s.mode = PlayMode::song;
        s.slideNoteProps = true;
        c.misc.pitchRange = 12;
        const auto linked = by == By::link || by == By::mainPitch;
        const AutomationTarget target = by == By::mainPitch || by == By::mainAutomation ? AutomationTarget { AutomationTargetKind::masterPitch, 0, 0, 0 }
                                                                                        : AutomationTarget { AutomationTargetKind::channelParam, 0, 0, channelPitchParam };
        const auto valueOf = [&] (float cents) { return target.kind == AutomationTargetKind::masterPitch ? fltarget::masterPitchValue (cents) : (cents / 100.0f + 48.0f) / 96.0f; };
        if (by == By::knob)
            c.sampler.pitch += pitch / 100.0f;
        s.channels = { c };
        if (linked)
            CHECK (s.setTargetValue (target, valueOf (before)));
        Pattern p;
        for (auto n : notes)
        {
            n.start = n.start * ppq / 96, n.length = n.length * ppq / 96;
            p.notes.push_back (n);
        }
        s.patterns = { p };
        Clip clip;
        clip.pattern = 0;
        clip.length = 4 * ppq;
        s.playlist = { clip };
        if (by == By::automation || by == By::mainAutomation)
        {
            Automation a;
            a.target = target;
            for (const auto& [at, cents] : { std::pair { 0, before }, { turn - 1, before }, { turn, pitch }, { 384, pitch } })
            {
                AutomationPoint q;
                q.tick = at * ppq / 96;
                q.value = valueOf (cents);
                a.points.push_back (q);
            }
            s.automations.push_back (a);
            Clip ac;
            ac.kind = ClipKind::automation;
            ac.automation = 0;
            ac.track = 3;
            ac.length = 4 * ppq;
            s.playlist.push_back (ac);
        }
        const auto sample = [&] (const std::string&) { return std::shared_ptr<const SampleData> (tone); };
        std::shared_ptr<const RackState> state = RackState::build (s, nullptr, rate, sample), old;
        RackRenderer rr;
        rr.prepare (rate, 250);
        LiveEventQueue live;
        const auto total = 384 * (int) tick; // (whole blocks)
        std::vector<float> l ((std::size_t) total), r ((std::size_t) total);
        for (int at = 0; at < total; at += 250)
        {
            if (linked && at == turn * 250)
            {
                CHECK (s.setTargetValue (target, valueOf (pitch)));
                old = state;
                state = RackState::build (s, old.get(), rate, sample);
            }
            if (by == By::wheel && (at == 0 || at == turn * 250))
            {
                NoteEvent e;
                e.type = NoteEvent::Type::control;
                e.channel = 0;
                e.key = NoteEvent::controlPitchBend;
                e.velocity = (at == 0 ? before : pitch) / 1200.0f;
                live.push (e);
            }
            rr.process (state.get(), true, (double) at * ticksPerSample (120.0, rate), 250, l.data() + at, r.data() + at, &live);
        }
        return l;
    };
    // the strongest pitch within 1.5 semitones of `cents` (from key 60) between two ticks
    const auto pitchAt = [&] (const std::vector<float>& x, double cents, int from, int to, double& level) {
        auto at = -1.0e9;
        level = 0.0;
        for (int c = -150; c <= 150; c += 5)
            if (const auto t = flparity190pi::tone (x, 440.0 * std::exp2 ((60 - 69 + (cents + c) / 100.0) / 12.0), from * tick, to * tick); t > level)
                level = t, at = cents + c;
        return at;
    };
    const auto with = [] (Note n, int colour) { n.colour = colour; return n; };
    for (const auto kind : { InstrumentKind::sampler, InstrumentKind::threeosc, InstrumentKind::synth, InstrumentKind::soundfont, InstrumentKind::tetra,
                             InstrumentKind::helix, InstrumentKind::braid, InstrumentKind::pocketSuperSaw, InstrumentKind::sytrus, InstrumentKind::harmless,
                             InstrumentKind::gms, InstrumentKind::dx10, InstrumentKind::minisynth, InstrumentKind::simsynth, InstrumentKind::poizone })
    {
        ChannelDef c;
        if (const auto made = natives::makeChannel (kind, {}))
            c = *made;
        c.instrument = kind;
        if (kind == InstrumentKind::synth)
            c.synth.osc[0].wave = Waveform::sine;
        if (kind == InstrumentKind::sampler)
            c.samplePath = "tone.wav";
        if (kind == InstrumentKind::soundfont)
            c.samplePath = font;
        // the wheel, a twelfth of its throw per 100 cents here: the channel's range, or the instrument's own one (its default patch)
        const auto ownRange = kind == InstrumentKind::soundfont || kind == InstrumentKind::pocketSuperSaw ? 2.0f : kind == InstrumentKind::braid ? 7.0f : 12.0f;
        for (const auto by : { By::knob, By::automation, By::link, By::wheel, By::mainPitch, By::mainAutomation })
        {
            // (LYNX Synth takes the pitch when a note starts and follows no move of it)
            const auto still = kind == InstrumentKind::synth && by != By::wheel;
            if (still && by == By::automation)
                continue;
            const auto scale = by == By::wheel ? ownRange / 12.0f : 1.0f;
            for (const auto& [before, pitch, turn] : { std::tuple { -100.0f, -100.0f, 48 }, { 0.0f, 0.0f, 48 }, { 50.0f, 50.0f, 48 }, { 100.0f, 100.0f, 48 },
                                                       { 700.0f, 700.0f, 48 }, { 0.0f, 100.0f, 48 }, { 0.0f, 100.0f, 144 } })
                for (const auto colours : { false, true })
                {
                    if (before != pitch && (by == By::knob || still))
                        continue;
                    std::vector<Note> notes { with (note (0, 384, 60, 0.8f), 0), with (note (96, 96, 65, 0.8f, true), 0) };
                    if (colours)
                        notes.push_back (with (note (0, 384, 79, 0.8f), 1));
                    const auto out = play (c, notes, by, before, pitch, turn);
                    const auto offset = (double) (pitch * scale);
                    double levelMid = 0.0, levelEnd = 0.0;
                    const auto mid = pitchAt (out, 250.0 + offset, 136, 152, levelMid), end = pitchAt (out, 500.0 + offset, 220, 360, levelEnd);
                    const auto ok = levelEnd > 1.0e-4 && std::abs (end - (500.0 + offset)) <= 10.0 && (turn > 96 || std::abs (mid - (250.0 + offset)) <= 40.0);
                    if (! ok)
                        std::printf ("  #547 kind %d, %s from %+.0f to %+.0f at tick %d%s: %+.0f half way (should be %+.0f), %+.0f after it (%+.0f), level %.5f\n", (int) kind,
                                     names[(int) by], before, pitch, turn, colours ? ", two colours" : "", mid, 250.0 + offset, end, 500.0 + offset, levelEnd);
                    CHECK (ok);
                }
        }
    }
    std::filesystem::remove_all (folder);
}

// A loop region that moves while audio is being recorded: each pass lies where the loop was when it was heard, not all of
// them at the loop's last place
TEST (round192e_passes_of_a_take_whose_loop_moved)
{
    using namespace lynx;
    // from 1000, latency 25 ticks; the loop 1000-2000 wraps once, is moved to 2000-3000 (Ctrl+B: reached without a jump) and wraps twice
    const auto place = takes::place (1000.0, 4400.0, 0.04, 625);
    const auto parts = takes::movedLoopPasses (place, { 1000.0, 3000.0, 4000.0 }, { 1000.0, 2000.0, 2000.0 });
    CHECK (parts.size() == 4);
    if (parts.size() == 4)
    {
        CHECK (parts[0].start == 975 && parts[0].length == 1025 && parts[0].offset == 0);
        CHECK (parts[1].start == 1000 && parts[1].length == 2000 && parts[1].offset == 1025);
        CHECK (parts[2].start == 2000 && parts[2].length == 1000 && parts[2].offset == 3025);
        CHECK (parts[3].start == 2000 && parts[3].length == 375 && parts[3].offset == 4025);
    }
    // a loop that did not move: the passes loopPasses makes; one without a wrap: the whole take, before the region too
    const auto plain = takes::place (1000.0, 2900.0, 0.04, 0);
    const auto same = takes::movedLoopPasses (plain, { 1000.0, 2000.0 }, { 1000.0, 1000.0 }), before = takes::loopPasses (plain, 1000, 2000);
    CHECK (same.size() == 3 && before.size() == 3);
    for (std::size_t k = 0; k < std::min (same.size(), before.size()); ++k)
        CHECK (same[k].start == before[k].start && same[k].length == before[k].length && same[k].offset == before[k].offset);
    const auto whole = takes::movedLoopPasses (plain, {}, {});
    CHECK (whole.size() == 1 && whole.front().start == 1000 && whole.front().length == 2900);
    // "the last pass plays": one of a 1/16 note or less is left out, a lone one is not
    CHECK (takes::movedLoopPasses (plain, { 1000.0, 2850.0 }, { 1000.0, 1000.0 }, 240).size() == 2);
}

// A jump in a punch take: what was played in the range after it is kept, at its place
TEST (round192e_a_jump_into_the_punch_range)
{
    using namespace lynx;
    // punch 4000-6000; from 1000, after 500 ticks a jump to 4500, 800 ticks recorded there; latency 25 ticks
    const auto place = takes::place (1000.0, 1325.0, 0.04, 625);
    CHECK (takes::punch (place, { { 4000, 6000 } }).empty()); // (without the jump: nothing, the take was lost)
    const auto once = takes::within (takes::movedLoopPasses (place, { 500.0 }, { 4500.0 }), { 4000, 6000 });
    CHECK (once.size() == 1);
    if (once.size() == 1)
        CHECK (once[0].start == 4500 && once[0].length == 800 && once[0].offset == 525);
    // back to the punch-in: both passes, each cut at the range
    const auto twice = takes::within (takes::movedLoopPasses (takes::place (3000.0, 3500.0, 0.04, 0), { 2000.0 }, { 3500.0 }), { 4000, 6000 });
    CHECK (twice.size() == 2);
    if (twice.size() == 2)
    {
        CHECK (twice[0].start == 4000 && twice[0].length == 1000 && twice[0].offset == 1000);
        CHECK (twice[1].start == 4000 && twice[1].length == 1000 && twice[1].offset == 2500);
    }
    CHECK (takes::within (once, { 0, 4000 }).empty());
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

// The Piano roll's time selection plays in Pattern mode (FL, tried live after issue #558): the arithmetic
TEST (pattern_range_loops_inside_the_pass)
{
    using namespace lynx;
    namespace pr = patternrange;
    const pr::Range r { 960, 2640 };
    constexpr std::int64_t bar = 3840;
    CHECK (pr::unpack (pr::pack (r)) == r && ! pr::unpack (pr::pack ({})).active() && ! pr::unpack (pr::pack ({ 5, 5 })).active());
    CHECK (pr::unpack (pr::pack ({ 0, 1 })) == (pr::Range { 0, 1 }));
    CHECK (pr::period ({}, bar, bar) == bar && pr::period (r, bar, bar) == bar && pr::period ({ 0, bar }, bar, bar) == bar);
    CHECK (pr::period ({ 0, bar + 1 }, bar, bar) == 2 * bar && pr::period ({ bar, 2 * bar }, bar, bar) == 2 * bar);

    auto l = pr::loopAt (r, 2 * bar, 1000.0);
    CHECK (l.start == 960.0 && l.end == 2640.0 && l.wrap == 2.0 * bar + 960.0);
    l = pr::loopAt (r, 2 * bar, l.wrap);
    CHECK (l.start == 2.0 * bar + 960.0 && l.end == 2.0 * bar + 2640.0 && l.wrap == 4.0 * bar + 960.0);
    CHECK (! pr::loopAt ({}, bar, 0.0).active() && ! pr::loopAt ({ 0, 2 * bar }, bar, 0.0).active());

    CHECK (pr::rebased (5.0 * bar + 100.0, bar, 2 * bar, true) == 100.0);
    CHECK (pr::rebased (bar + 100.0, 2 * bar, bar, false) == 0.0 && pr::rebased (100.0, 2 * bar, bar, false) == 100.0);

    // recorded: just after the wrap minus the output's delay = the end of the pass before; the first pass may come from before it
    const auto pass = 2.0 * bar;
    pr::Played played, none;
    played.reset (r);
    none.reset ({});
    CHECK (played.heard (2 * bar, pass + 950.0) == 2630.0); // (just after a wrap, the output's delay taken off)
    CHECK (played.heard (2 * bar, pass + 970.0) == pass + 970.0 && played.heard (2 * bar, 100.0) == 100.0);
    CHECK (played.heard (2 * bar, 2645.0) == pass + 965.0); // (a hair past the end: the wrap was heard)
    CHECK (none.heard (2 * bar, pass + 950.0) == pass + 950.0);
    CHECK (played.held (2 * bar, 2600.0, pass + 1000.0) == 80.0); // 40 before the end, 40 after the start
    CHECK (played.held (2 * bar, 1000.0, 1100.0) == 100.0 && none.held (bar, 100.0, bar + 100.0) == bar);

    // where the playhead is drawn
    auto s = Song::makeDefault();
    s.mode = PlayMode::pattern;
    s.patterns[0].lengthTicks = bar;
    CHECK (transportedit::patternPlayhead (s, 0, bar + 10.0) == 10.0);
    CHECK (transportedit::patternPlayhead (s, 0, bar + 10.0, -1.0, 2 * bar) == bar + 10.0);

    // what plugins are told
    HostRun run;
    run.range = r;
    s.patterns[0].lengthTicks = 2 * bar;
    const auto wrap = hostPositionWrap (s, s.songLength(), run);
    CHECK (wrap.at == 2640.0 && wrap.to == 960.0);
    CHECK (hostPositionTick (s, 2.0 * bar + 1000.0, s.songLength(), run) == 1000.0);
}

// The range moved while a take records: every note where it was heard. Playback is walked through as the audio callback does it, tick
// by tick, and each event stamped with the output's delay
TEST (round192e_notes_while_the_pattern_range_moves)
{
    using namespace lynx;
    namespace pr = patternrange;
    constexpr std::int64_t bar = 3840, length = 4 * bar;
    struct Step
    {
        std::int64_t after; // ticks played
        pr::Range range;
    };
    struct Case
    {
        const char* name;
        pr::Range first;
        std::int64_t from;
        std::vector<Step> steps;
    };
    const pr::Range two { bar, 3 * bar }, three { 2 * bar, 4 * bar }, one { 0, 2 * bar }, last { 3 * bar, 4 * bar };
    const std::vector<Case> cases {
        { "it stays", two, bar, {} },
        { "moved ahead in a later pass", two, bar, { { 2 * bar + 2800, three } } },
        { "moved ahead in the first pass", two, bar, { { 1000, three } } },
        { "moved back behind the position", three, 2 * bar, { { 2 * bar + 5000, one } } },
        { "moved back, still ahead", last, 0, { { 1000, two } } },
        { "moved twice in one pass", two, bar, { { 2 * bar + 500, three }, { 2 * bar + 2000, last } } },
        { "ahead and back again in one pass", two, bar, { { 2 * bar + 500, last }, { 2 * bar + 2000, two } } },
        { "taken away and made again", two, bar, { { 2 * bar + 500, {} }, { 6 * bar, two } } },
        { "made in a later pass", {}, bar, { { 5 * bar, three } } },
    };
    for (const auto& c : cases)
        for (const auto delay : { 0, 30 })
        {
            Song song = Song::makeDefault();
            song.mode = PlayMode::pattern;
            song.currentPattern = 0;
            song.patterns[0].lengthTicks = length;
            NoteRecorder recorder;
            recorder.begin (length);
            recorder.setRange (c.first, length);
            auto range = c.first;
            auto position = (double) c.from;
            std::vector<double> way; // the position at every tick played
            std::vector<std::pair<int, double>> notes; // key, where it was heard
            std::size_t step = 0;
            for (std::int64_t played = 0; played < 16 * bar; ++played)
            {
                if (step < c.steps.size() && played == c.steps[step].after)
                {
                    range = c.steps[step++].range;
                    recorder.changeRange (range, length, position);
                }
                const auto loop = pr::loopAt (range, length, position);
                if (loop.active() && position >= loop.end) // (past a range that came behind it)
                    position = loop.wrap;
                way.push_back (position);
                // (every 317 ticks, so that some fall right behind each wrap; stamped with the position less the delay)
                const auto event = [&] (bool on, int key) {
                    RecordedEvent e;
                    e.tick = position - (double) delay;
                    e.channel = 0;
                    e.key = key;
                    e.velocity = 1.0f;
                    e.on = on;
                    recorder.add (song, e);
                };
                if (played >= delay && played % 317 == 0 && (int) notes.size() < 128)
                {
                    notes.push_back ({ (int) notes.size(), std::fmod (way[(std::size_t) (played - delay)], (double) length) });
                    event (true, notes.back().first);
                }
                else if (! notes.empty() && played % 317 == 200)
                    event (false, notes.back().first);
                position += 1.0;
                if (const auto now = pr::loopAt (range, length, position - 1.0); now.active() && position >= now.end)
                    position = now.wrap;
            }
            recorder.end (song, position);
            auto right = 0;
            for (const auto& n : recorder.takeFinished())
                right += std::abs ((double) n.start - notes[(std::size_t) n.key].second) <= 1.0 && n.length == 200 ? 1 : 0;
            if (right != (int) notes.size())
                std::printf ("  %s, delay %d: %d of %d notes\n", c.name, delay, right, (int) notes.size());
            CHECK (right == (int) notes.size());
        }
}

// Render-ahead goes the way the audio callback goes: the same blocks, whatever their size and tempo
TEST (pattern_range_render_ahead_plan)
{
    using namespace lynx;
    using namespace lynx::renderahead;
    constexpr std::int64_t bar = 3840;
    for (const auto block : { 64, 512, 4096 })
        for (const auto bpm : { 120.0, 93.0 })
        {
            TransportModel m;
            m.sampleRate = 44100.0;
            m.deviceBlock = block;
            m.songMode = false;
            m.range = { 960, 2640 };
            m.patternPass = 2 * bar;
            const auto tps = transportTps (bpm, 44100.0);
            const auto pass = (int) std::ceil (1680.0 / tps);
            auto position = 960.0;
            auto samples = 0;
            auto ok = true;
            for (int k = 0, done = 0; k < 4000 && samples < 6 * pass; ++k)
            {
                const auto sb = planSubBlock (m, position, done, tps);
                const auto expected = 960.0 + (samples % pass) * tps;
                ok = ok && sb.samples > 0 && std::abs (std::fmod (sb.start, 2.0 * bar) - expected) < 1.0e-6;
                ok = ok && samples % pass + sb.samples <= pass; // (never over the end)
                samples += sb.samples;
                done = (done + sb.samples) % block;
                position = sb.next;
            }
            CHECK (ok);
            // past the end: on from the start at once; before the start: into the range
            const auto late = planSubBlock (m, 3000.0, 0, tps);
            CHECK (late.start == 2.0 * bar + 960.0 && late.samples == std::min (block, pass) && late.next > late.start);
            CHECK (planSubBlock (m, 100.0, 0, tps).start == 100.0);
        }
}

// Recording with it: the notes stay inside, where they were heard (the take runs as the engine runs it)
TEST (pattern_range_recording)
{
    using namespace lynx;
    constexpr std::int64_t bar = 3840;
    auto s = Song::makeDefault();
    s.mode = PlayMode::pattern;
    s.patterns.resize (1);
    s.currentPattern = 0;
    s.patterns[0].notes.clear();
    s.patterns[0].lengthTicks = 2 * bar;
    const patternrange::Range range { 960, 2640 };
    constexpr auto pass = 2.0 * bar;
    const auto take = [&] (double on, double off, std::int64_t grid) {
        auto song = s;
        NoteRecorder recorder;
        recorder.begin (2 * bar);
        recorder.setRange (range, 2 * bar);
        recorder.add (song, { on, 0, 60, 0.8f, true });
        recorder.add (song, { off, 0, 60, 0.0f, false });
        TakeQuantize q;
        q.grid = grid;
        std::vector<int> cleared;
        commitNoteBatch (song, recorder, recorder.takeFinished(), RecordMode::overdub, q, cleared, true, true, 0, -1);
        const auto& notes = song.patterns[0].notes;
        return notes.size() == 1 && song.patterns[0].lengthTicks == 2 * bar ? std::pair { notes[0].start, notes[0].length } : std::pair<std::int64_t, std::int64_t> { -1, -1 };
    };
    CHECK ((take (1000.0, 1200.0, 0) == std::pair<std::int64_t, std::int64_t> { 1000, 200 }));
    CHECK ((take (3.0 * pass + 1000.0, 3.0 * pass + 1200.0, 0) == std::pair<std::int64_t, std::int64_t> { 1000, 200 })); // the fourth pass
    CHECK ((take (2500.0, pass + 1060.0, 0) == std::pair<std::int64_t, std::int64_t> { 2500, 240 }));                    // held over its end
    CHECK ((take (pass + 940.0, pass + 1160.0, 0) == std::pair<std::int64_t, std::int64_t> { 2620, 220 }));             // stamped before the wrap
    CHECK ((take (2600.0, pass + 1000.0, 240) == std::pair<std::int64_t, std::int64_t> { 960, 80 }));                   // quantised to its end: its start
}

// ... and the tempo of its events holds past the pattern's end as the other events' values do
TEST (round192e_the_patterns_tempo_events_follow_the_played_pass)
{
    using namespace lynx;
    auto song = Song::makeDefault();
    song.mode = PlayMode::pattern;
    song.bpm = 120.0;
    song.currentPattern = 0;
    auto& p = song.patterns[0];
    p.notes.clear();
    p.lengthTicks = 3840;
    PatternEvents tempo;
    tempo.target.kind = AutomationTargetKind::tempo;
    tempo.events = { { 0, valueFromTempo (120.0) }, { 2880, valueFromTempo (122.0) } };
    p.events.clear();
    p.events.push_back (tempo);
    const auto at = [&song] (double tick, double pass) { return (int) std::lround (tempomap::tempoAt (song, tick, pass)); };
    CHECK (at (480.0, 0.0) == 120 && at (3000.0, 0.0) == 122 && at (3840.0 + 480.0, 0.0) == 120); // the pattern's own length
    const auto pass = (double) patternrange::period (song, { 0, 4 * 3840 });
    CHECK (at (3840.0 + 480.0, pass) == 122 && at (3 * 3840.0 + 480.0, pass) == 122 && at (4 * 3840.0 + 480.0, pass) == 120);
}

// Issue #565: an edge of a range drawn on a ruler is the grid line nearest to the pointer, never before the start
TEST (issue565_a_ranges_edge_is_the_nearest_grid_line)
{
    using lynx::noteedit::rangeEdge;
    for (const std::int64_t step : { 40, 240, 320, 960, 3840 })
    {
        const auto at = [step] (double cells) { return cells * (double) step; };
        CHECK (rangeEdge (at (2.3), step) == 2 * step && rangeEdge (at (2.7), step) == 3 * step && rangeEdge (at (0.4), step) == 0);
        CHECK (rangeEdge (at (-0.2), step) == 0 && rangeEdge (at (-7.6), step) == 0);
    }
    CHECK (rangeEdge (1000.4, 1) == 1000 && rangeEdge (1000.6, 1) == 1001 && rangeEdge (-3.0, 1) == 0); // Alt, no snap: whole ticks
    CHECK (rangeEdge (1000.0, 960, { 400, 1100, 980 }, 50.0) == 980 && rangeEdge (1000.0, 960, { 1080 }, 50.0) == 960); // an edge near it first
    CHECK (rangeEdge (1500.0, 960, { 400 }, 50.0) == 1920);
}

// Shift+drag of a time selection: FL snaps the distance, not the place
TEST (issue565_a_dragged_range_moves_by_the_nearest_distance)
{
    using lynx::ruler::dragBy;
    std::int64_t anchor = 3700;
    CHECK (dragBy (960, anchor, 3900, 960) == 0 && anchor == 3700);   // over a line, less than half a step
    CHECK (dragBy (960, anchor, 4200, 960) == 960 && anchor == 4660); // more than half
    CHECK (dragBy (1920, anchor, 4660, 960) == 0);                    // the same drag, held still
    CHECK (dragBy (1920, anchor, 3600, 960) == -960 && anchor == 3700);
    CHECK (dragBy (1000, anchor, -2000, 960) == -1000 && anchor == 2700); // not before the start
    CHECK (dragBy (0, anchor, 3700, 960) == 960);                         // ...and on from there
    anchor = 100;
    CHECK (dragBy (500, anchor, 117, 1) == 17 && dragBy (517, anchor, 90, 1) == -27); // Alt
}

// Why a kept recording has nothing on the Playlist: the message says it, so it has to be true
TEST (round192e_why_a_take_is_not_on_the_playlist)
{
    using namespace lynx;
    using takes::Unplaced;
    const std::vector<PunchRange> range { { 4000, 6000 } }, two { { 4000, 6000 }, { 9000, 9500 } };
    const auto at = [] (std::int64_t start, std::int64_t length) {
        takes::Part p;
        p.start = start;
        p.length = length;
        return p;
    };
    CHECK (takes::whyUnplaced ({ at (0, 3000) }, range) == Unplaced::before);
    CHECK (takes::whyUnplaced ({ at (0, 4000) }, two) == Unplaced::before);
    CHECK (takes::whyUnplaced ({ at (6000, 100) }, range) == Unplaced::after);
    CHECK (takes::whyUnplaced ({ at (6500, 1000) }, two) == Unplaced::outside); // (between two parts)
    CHECK (takes::whyUnplaced ({ at (0, 3000), at (7000, 500) }, range) == Unplaced::outside); // (jumped over it)
    CHECK (takes::whyUnplaced ({}, range) == Unplaced::tooShort);
    CHECK (takes::whyUnplaced ({ at (0, 3000) }, {}) == Unplaced::unknown);
}
