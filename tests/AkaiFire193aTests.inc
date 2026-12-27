// The Akai Fire's messages (issue #380, round 193a): core/AkaiFire.h against the format SEGGER published.
#include "core/AkaiFire.h"

TEST (fire193a_pad_colours_are_the_published_message)
{
    using namespace lynx::fire;
    using Bytes = std::vector<std::uint8_t>;
    // part 2's example: one pad (23h) in full blue
    CHECK (padsMessage ({ { 0x23, { 0, 0, 255 } } }) == (Bytes { 0xF0, 0x47, 0x7F, 0x43, 0x65, 0x00, 0x04, 0x23, 0x00, 0x00, 0x7F, 0xF7 }));
    // all of them: 256 bytes, sent as 02 00
    std::vector<std::pair<int, Colour>> all;
    for (int i = 0; i < pads; ++i)
        all.push_back ({ i, { 255, 128, 1 } });
    const auto m = padsMessage (all);
    CHECK (m.size() == 264 && m[5] == 0x02 && m[6] == 0x00 && m.front() == 0xF0 && m.back() == 0xF7);
    for (std::size_t i = 0; i < 64; ++i)
        CHECK (m[7 + i * 4] == i && m[8 + i * 4] == 0x7F && m[9 + i * 4] == 0x40 && m[10 + i * 4] == 0x00);
    CHECK (std::all_of (m.begin() + 1, m.end() - 1, [] (std::uint8_t b) { return b < 0x80; }));
    CHECK (padsMessage ({}).empty() && padsMessage ({ { -1, {} }, { 64, {} } }).empty());
}

TEST (fire193a_display_dots_land_where_published)
{
    using namespace lynx::fire;
    const auto dot = [] (int x, int y) {
        Picture p;
        p.set ((std::size_t) (y * displayWidth + x));
        return displayMessage (p);
    };
    const auto empty = displayMessage ({});
    // F0 47 7F 43 0E, 1175 bytes (4 + 8192 dots, 7 to a byte), bands 0…7, columns 0…127
    const std::vector<std::uint8_t> head { 0xF0, 0x47, 0x7F, 0x43, 0x0E, 0x09, 0x17, 0x00, 0x07, 0x00, 0x7F };
    CHECK (empty.size() == 7 + 1175 + 1 && std::equal (head.begin(), head.end(), empty.begin()) && empty.back() == 0xF7);
    CHECK (std::all_of (empty.begin() + 11, empty.end() - 1, [] (std::uint8_t b) { return b == 0; }));
    // dot (x, y) -> the byte after the head and its bit, as part 3 numbers them (bit n of a block of 7 columns: byte n / 7, bit n % 7)
    struct Place { int x, y, number, block; };
    for (const auto& p : { Place { 0, 0, 13, 0 }, Place { 0, 1, 0, 0 }, Place { 0, 7, 6, 0 }, Place { 1, 2, 7, 0 }, Place { 6, 0, 49, 0 }, Place { 6, 7, 42, 0 },
                           Place { 7, 0, 13, 1 }, Place { 0, 8, 25, 18 }, Place { 127, 63, 12, 146 } })
    {
        // (column 128 of the strip, x 0 of the second band, is place 2 of block 18; column 1023 is place 1 of block 146)
        auto want = empty;
        want[11 + (std::size_t) (p.block * 8 + p.number / 7)] = (std::uint8_t) (1 << (p.number % 7));
        CHECK (dot (p.x, p.y) == want);
    }
    // every dot has a place of its own
    Picture full;
    full.set();
    const auto lit = displayMessage (full);
    auto count = 0;
    for (std::size_t i = 11; i + 1 < lit.size(); ++i)
        for (int b = 0; b < 8; ++b)
            count += (lit[i] >> b) & 1;
    CHECK (count == displayWidth * displayHeight && std::all_of (lit.begin() + 1, lit.end() - 1, [] (std::uint8_t b) { return b < 0x80; }));
}

TEST (fire193a_pads_go_out_in_one_message_and_not_sooner_than_30_ms_apart)
{
    using namespace lynx::fire;
    PadLights lights;
    CHECK (lights.next (0.0, false).size() == 264); // a device just opened: every pad, the dark ones too
    CHECK (lights.next (1000.0, false).empty());     // nothing changed
    // a thousand changes in a second
    auto messages = 0;
    for (int ms = 0; ms < 1000; ++ms)
    {
        lights.set (ms % 64, { (std::uint8_t) (ms / 4), 200, 0 });
        messages += lights.next (2000.0 + ms, false).empty() ? 0 : 1;
    }
    CHECK (messages >= 32 && messages <= 34);
    // a slow device gets one message with the last colours once it is free
    lights.clear();
    CHECK (! lights.next (4000.0, false).empty());
    for (int i = 0; i < 200; ++i)
    {
        lights.set (5, { (std::uint8_t) i, 0, 0 });
        CHECK (lights.next (5000.0 + i * 40, true).empty());
    }
    lights.set (5, { 254, 0, 0 });
    CHECK (lights.next (20000.0, false) == padsMessage ({ { 5, { 254, 0, 0 } } }));
    CHECK (lights.next (21000.0, false).empty());
    lights.forget(); // plugged in again
    CHECK (lights.next (22000.0, false).size() == 264);
}

// --- what the pads, buttons and knobs do (core/FirePads.h) -----------------------------------------------------------------
#include "core/FirePads.h"

namespace fire193a
{
using namespace c190aw;
using lynx::fire::Colour;
using lynx::fire::FirePads;

// LYNX with six channels: 2 holds a melody, 3 repeats after 8 steps
struct FireSurface final : FakeSurface
{
    FireSurface() : FakeSurface (4, 6, 6) {}
    std::vector<std::vector<bool>> rows = std::vector<std::vector<bool>> (6, std::vector<bool> (64));
    int length = 16, sounding = -1;
    bool automatic = true, melody = true;
    std::uint64_t where = 1;
    std::bitset<128> linked;
    Clips view = Clips::none;
    std::map<std::string, float> tones;

    std::string said()
    {
        std::string all;
        for (const auto& d : log)
            all += (all.empty() ? "" : "; ") + d;
        log.clear();
        return all;
    }
    void say (const std::string& what) const { log.push_back (what); }
    static std::string at (int a, int b) { return std::to_string (a) + "/" + std::to_string (b); }

    bool noteLinkedByHand (int n, int) const override { return linked.test ((std::size_t) n); }
    std::uint64_t place() const override { return where; }
    PadRow padRow (int c, int first) const override
    {
        PadRow r;
        r.kind = c == 2 && melody ? PadRow::Kind::notes : PadRow::Kind::steps;
        r.steps = length;
        r.grows = automatic;
        r.loop = c == 3 ? 8 : 0;
        r.playing = sounding;
        r.colour = 0xFF0000FFu;
        for (int i = 0; i < 16; ++i)
        {
            auto s = first + i;
            if (r.loop > 0 && s >= r.loop && s < r.steps)
                s %= r.loop;
            r.on[(std::size_t) i] = s < 64 && rows[(std::size_t) c][(std::size_t) s];
        }
        return r;
    }
    void setPadStep (int c, int s, bool on) override
    {
        rows[(std::size_t) c][(std::size_t) s] = on;
        say ((on ? "on " : "off ") + at (c, s));
    }
    void turnStep (int c, int s, StepValue v, float) override { say ("turn " + at (c, s) + " " + std::to_string ((int) v)); }
    void loopRow (int c, int n) override { say ("loop " + std::to_string (c) + " after " + std::to_string (n)); }
    void burnLoop (int c) override { say ("burn " + std::to_string (c)); }
    void soloChannel (int c) override { say ("solo channel " + std::to_string (c)); }
    void routeChannel (int c, int by) override { say ("route " + std::to_string (c) + " by " + std::to_string (by)); }
    float tone (Tone t, int i) const override { const auto it = tones.find (at ((int) t, i)); return it != tones.end() ? it->second : 0.5f; }
    void setTone (Tone t, int i, float v) override { tones[at ((int) t, i)] = v; say ("tone " + at ((int) t, i) + " " + f (v)); }
    int drumNote (int pad) const override { return pad < 32 ? 36 + pad : -1; }
    void playChannel (int c, float, bool on) override { say ((on ? "play " : "end ") + std::to_string (c)); }
    void extra (Extra e) override { say ("extra " + std::to_string ((int) e)); }
    Clips clips() const override { return view; }
    void sayNoClips() override { say ("no clips"); }
    int listTracks() const override { return 20; }
    int listClips (int t) const override { return t == 1 ? 3 : 0; }
    ClipState listClip (int, int) const override { return ClipState::filled; }
    void playListClip (int t, int c, bool on, bool all) override { say ((on ? "list " : "list up ") + at (t, c) + (all ? " all" : "")); }
    void stopListTrack (int t) override { say ("stop " + std::to_string (t)); }
};

struct Bench
{
    FireSurface lynx;
    FirePads fire;
    double now = 0.0;
    std::map<int, int> light; // controller -> value, as the device has them
    std::vector<std::vector<std::uint8_t>> sent;

    void send (int a, int b, int c)
    {
        const std::uint8_t m[] { (std::uint8_t) a, (std::uint8_t) b, (std::uint8_t) c };
        fire.input (m, 3, lynx);
    }
    void down (int note, int velocity = 90) { send (0x90, note, velocity); }
    void up (int note) { send (0x80, note, 0); }
    void press (int note) { down (note); up (note); }
    void turn (int controller, int ticks) { send (0xB0, controller, ticks & 0x7F); }
    static int pad (int row, int column) { return 0x36 + row * 16 + column; }
    void with (int modifier, int note) { down (modifier); press (note); up (modifier); }
    Colour look (int row, int column)
    {
        show();
        return fire.shown (row * 16 + column);
    }
    void show (bool busy = false)
    {
        now += 33.0;
        fire.refresh (lynx, [this] (const std::uint8_t* b, std::size_t n) { take (b, n); }, busy, now);
    }
    void take (const std::uint8_t* b, std::size_t n)
    {
        sent.emplace_back (b, b + n);
        if (n == 3)
            light[b[1]] = b[2];
    }
};
constexpr int stepB = 0x2C, noteB = 0x2D, drumB = 0x2E, performB = 0x2F, shiftB = 0x30, altB = 0x31, gridL = 0x22, gridR = 0x23, selectB = 0x19,
              selectTurn = 0x76, bankB = 0x1A, patternUp = 0x1F, patternDown = 0x20, round1 = 0x24;
const std::string cmd (Command c) { return "command " + std::to_string ((int) c); }
} // namespace fire193a

TEST (fire193a_step_pads_set_and_remove_steps)
{
    using namespace fire193a;
    Bench b;
    b.press (Bench::pad (0, 4)); // set on the press ...
    CHECK (b.lynx.said() == "on 0/4");
    b.down (Bench::pad (0, 4)); // ... taken away on the release
    CHECK (b.lynx.said().empty());
    b.up (Bench::pad (0, 4));
    CHECK (b.lynx.said() == "off 0/4");

    // a knob turned while a step is held edits it, and it stays
    b.press (Bench::pad (1, 2));
    b.lynx.said();
    b.down (Bench::pad (1, 2));
    b.turn (0x10, 3);
    b.turn (0x12, -1);
    b.up (Bench::pad (1, 2));
    CHECK (b.lynx.said() == "turn 1/2 0; turn 1/2 2" && b.lynx.rows[1][2]);

    // held into another pattern or project: nothing ends there
    b.lynx.rows[0][0] = true;
    b.down (Bench::pad (0, 0));
    b.lynx.where = 2;
    b.up (Bench::pad (0, 0));
    CHECK (b.lynx.said().empty() && b.lynx.rows[0][0]);
}

TEST (fire193a_a_pad_never_changes_a_melody)
{
    using namespace fire193a;
    Bench b;
    b.lynx.rows[2][5] = true;
    b.press (Bench::pad (2, 5));
    b.press (Bench::pad (2, 6));
    CHECK (b.lynx.said() == "select channel 2; select channel 2" && b.lynx.rows[2][5] && ! b.lynx.rows[2][6]);
    // and it looks different: no colour of the channel's, white where a note starts
    const auto note = b.look (2, 5), none = b.look (2, 6), step = b.look (1, 6);
    CHECK (note.red == note.blue && note.red > none.red && none.red == none.blue && none.red > 0 && step.red == 0 && step.blue > 0);
    // a row that became a melody while its step was held keeps it
    b.lynx.melody = false;
    b.down (Bench::pad (2, 5));
    b.lynx.melody = true;
    b.turn (0x10, 1);
    b.up (Bench::pad (2, 5));
    CHECK (b.lynx.rows[2][5] && b.lynx.said().find ("turn 2") == std::string::npos);
}

TEST (fire193a_steps_follow_the_patterns_own_length)
{
    using namespace fire193a;
    Bench b;
    // set to 12 steps: the pads after them are dark and do nothing, and the view has nowhere to go
    b.lynx.length = 12;
    b.lynx.automatic = false;
    CHECK (! (b.look (0, 11) == Colour {}) && b.look (0, 12) == Colour {} && b.look (0, 15) == Colour {});
    b.press (Bench::pad (0, 12));
    b.press (gridR);
    CHECK (b.lynx.said().empty() && b.fire.firstStep() == 0);
    // automatic: a faint pad after the end sets a step, which makes the pattern longer
    b.lynx.automatic = true;
    CHECK (! (b.look (0, 13) == Colour {}) && b.look (0, 13).blue < b.look (0, 11).blue);
    b.press (Bench::pad (0, 13));
    CHECK (b.lynx.said() == "on 0/13");
    // set to 32: four steps at a time, one with SHIFT, up to the last sixteen
    b.lynx.length = 32;
    b.lynx.automatic = false;
    b.press (gridR);
    b.with (shiftB, gridR);
    CHECK (b.fire.firstStep() == 5);
    b.press (Bench::pad (0, 0));
    CHECK (b.lynx.said() == "on 0/5");
    for (int i = 0; i < 9; ++i)
        b.press (gridR);
    CHECK (b.fire.firstStep() == 16);
    for (int i = 0; i < 9; ++i)
        b.press (gridL);
    CHECK (b.fire.firstStep() == 0);
    // a repeat shows its step dimmer, and a press there edits the step it repeats
    b.lynx.rows[3][1] = true;
    CHECK (b.look (3, 9).blue > 0 && b.look (3, 9).blue < b.look (3, 1).blue);
    b.press (Bench::pad (3, 9));
    CHECK (b.lynx.said() == "off 3/1");
}

TEST (fire193a_buttons_and_knobs)
{
    using namespace fire193a;
    Bench b;
    b.press (0x33);
    b.press (0x34);
    b.press (0x35);
    b.press (0x32);
    CHECK (b.lynx.said() == cmd (Command::play) + "; " + cmd (Command::stop) + "; " + cmd (Command::record) + "; " + cmd (Command::loop));
    b.with (shiftB, 0x33);
    b.with (shiftB, 0x34);
    b.with (shiftB, 0x35);
    b.with (shiftB, 0x32);
    b.with (shiftB, noteB);
    b.with (shiftB, drumB);
    b.with (shiftB, 0x21);
    b.press (0x21);
    CHECK (b.lynx.said() == "extra 0; extra 1; extra 2; " + cmd (Command::metronome) + "; extra 3; " + cmd (Command::tapTempo) + "; " + cmd (Command::undo) + "; extra 4");
    CHECK (b.fire.mode() == FirePads::Mode::step);
    b.press (patternUp);
    b.press (patternDown);
    CHECK (b.lynx.said() == cmd (Command::previousPattern) + "; " + cmd (Command::nextPattern));
    b.press (round1 + 1);
    b.with (shiftB, round1 + 1);
    b.with (altB, round1 + 3);
    CHECK (b.lynx.said() == "channel mute 1 on; solo channel 1; select channel 3");
    // SELECT: the rows; with ALT the channel, with SHIFT the mixer track; pressed: the channel's mixer track
    b.turn (selectTurn, 1);
    CHECK (b.fire.firstRow() == 1 && b.lynx.said().empty());
    b.turn (selectTurn, 60);
    CHECK (b.fire.firstRow() == 2);
    b.down (altB);
    b.turn (selectTurn, -3);
    b.up (altB);
    CHECK (b.lynx.said() == "select channel 0" && b.fire.firstRow() == 0);
    b.down (shiftB);
    b.turn (selectTurn, 2);
    b.up (shiftB);
    CHECK (b.lynx.said() == "select track 3");
    b.press (selectB);
    b.turn (selectTurn, -1);
    b.press (selectB);
    CHECK (b.lynx.said() == "route 0 by -1");
    // the knobs by bank: channel, mixer, the instrument's controls 1-4 and 5-8 (this one has six)
    b.turn (0x12, 64 + 63); // one tick down
    CHECK (b.lynx.said() == "tone 0/0 0.492");
    b.press (bankB);
    b.turn (0x13, 1);
    CHECK (b.lynx.said() == "tone 3/3 0.508");
    b.press (bankB);
    b.turn (0x11, 1);
    b.press (bankB);
    b.turn (0x11, 1);
    b.turn (0x12, 1);
    CHECK (b.lynx.said() == "param 1 0.258; param 5 0.258");
    b.with (shiftB, bankB);
    CHECK (b.fire.knobs() == FirePads::Knobs::channel);
    b.down (0x10); // (touched)
    b.up (0x10);
    CHECK (b.lynx.said().empty());
}

TEST (fire193a_note_and_drum_pads_play_and_let_go)
{
    using namespace fire193a;
    Bench b;
    b.press (noteB);
    CHECK (b.fire.noteOf (48) == 48 && b.fire.noteOf (49) == 50 && b.fire.noteOf (55) == 60); // the bottom row: C D ... C
    CHECK (b.fire.noteOf (32) == -1 && b.fire.noteOf (33) == 49 && b.fire.noteOf (35) == -1 && b.fire.noteOf (16) == 72);
    b.down (Bench::pad (3, 0));
    b.press (gridR); // an octave up while it is held: the note that began ends
    b.up (Bench::pad (3, 0));
    b.press (Bench::pad (3, 0));
    CHECK (b.lynx.said() == "note on 48 0.787; note off 48 0.000; note on 60 0.787; note off 60 0.000");
    b.press (Bench::pad (2, 0)); // no key there
    CHECK (b.lynx.said().empty());
    // Accent: the pad's own velocity
    b.with (shiftB, stepB);
    b.down (Bench::pad (3, 0), 127);
    CHECK (b.lynx.said() == "note on 60 1.000");
    b.press (drumB); // another mode, still held
    b.up (Bench::pad (3, 0));
    CHECK (b.lynx.said() == "note off 60 0.000");
    b.with (shiftB, stepB);
    b.press (gridL);
    b.press (Bench::pad (3, 0));
    b.press (Bench::pad (0, 7));
    b.press (Bench::pad (0, 8));
    CHECK (b.lynx.said() == "note on 36 0.787; note off 36 0.000; note on 67 0.787; note off 67 0.000");
    b.press (selectB); // the layouts: a pad per channel
    b.turn (selectTurn, 1);
    b.press (selectB);
    b.press (Bench::pad (0, 5));
    b.press (Bench::pad (0, 6));
    CHECK (b.lynx.said() == "play 5; end 5");
    // the device goes with a pad down: no note hangs
    b.press (noteB);
    b.down (Bench::pad (3, 1));
    b.lynx.said();
    b.fire.letGo (b.lynx);
    CHECK (b.lynx.said() == "note off 50 0.000");
}

TEST (fire193a_perform_plays_what_is_on_the_screen)
{
    using namespace fire193a;
    Bench b;
    // nothing there: dark pads, the hint line says why, no layout is changed
    b.press (performB);
    b.press (Bench::pad (0, 0));
    CHECK (b.lynx.said() == "no clips; no clips");
    for (int i = 0; i < 64; ++i)
        CHECK (b.look (i / 16, i % 16) == Colour {});
    // the clip grid: columns are its tracks, rows its scenes
    b.lynx.view = Surface::Clips::grid;
    b.lynx.FakeSurface::clips[{ 2, 1 }] = ClipState::playing;
    CHECK (b.look (1, 2).green > b.look (1, 2).red && b.look (0, 2) == Colour {});
    b.down (Bench::pad (1, 2));
    b.press (patternDown); // moved on while it is held: its own clip is let go
    b.up (Bench::pad (1, 2));
    b.press (round1 + 1);
    b.with (altB, Bench::pad (0, 0));
    CHECK (b.lynx.said() == "clip 2 1; clip up 2 1; scene 5; scene 4");
    // the Playlist in Performance mode: rows are its tracks, columns the clips before the Start marker
    b.lynx.view = Surface::Clips::playlist;
    CHECK (b.look (1, 2).red > 0 && b.look (1, 3) == Colour {} && b.look (0, 0) == Colour {});
    b.press (Bench::pad (1, 2));
    b.with (altB, Bench::pad (1, 0));
    b.press (Bench::pad (1, 3));
    b.press (round1 + 1);
    CHECK (b.lynx.said() == "list 1/2; list up 1/2; list 1/0 all; list up 1/0; stop 1");
    // the overview: a pad is four rows of sixteen
    b.with (shiftB, performB);
    CHECK (b.look (0, 0).red > 0 && b.look (1, 0) == Colour {});
    b.press (Bench::pad (1, 0));
    b.press (round1);
    CHECK (b.lynx.said() == "stop 4");
}

TEST (fire193a_what_is_linked_by_hand_is_left_alone)
{
    using namespace fire193a;
    const auto library = Library::builtIn();
    const auto profile = library.find ("akai-fire");
    CHECK (profile != nullptr);
    // found by the two names only, switched off like any profile: then it is plain MIDI
    CHECK (library.detect ("Akai Fire") == profile && library.detect ("FL STUDIO FIRE 2") == profile);
    CHECK (library.detect ("Fireface UCX Midi") == nullptr && library.detect ("Fire") == nullptr);
    CHECK (library.resolve (genericChoice, "Akai Fire") == nullptr && library.resolve ("akai-fire", "Fire") == profile);

    // a linked knob goes to its link, on the MIDI thread's side already
    const Claims claims (*profile);
    const std::uint8_t knob[] { 0xB0, 0x11, 1 }, otherKnob[] { 0xB0, 0x12, 1 }, pad[] { 0x90, 0x36, 90 }, unused[] { 0x90, 0x00, 90 };
    CHECK (! claims.takes (knob, 3, std::uint64_t (1) << 0x11, 0) && claims.takes (otherKnob, 3, std::uint64_t (1) << 0x11, 0));
    CHECK (claims.takes (pad, 3, 0, 0) && ! claims.takes (unused, 3, 0, 0));

    // and what is linked shows nothing of the mode's (a linked pad's or button's press never arrives: the engine gives it to the link)
    Bench b;
    b.lynx.linked.set (0x36);
    b.lynx.linked.set (0x33);
    CHECK (b.look (0, 0) == Colour {} && ! (b.look (0, 1) == Colour {}));
    CHECK (b.light[0x33] == 0 && b.light[0x34] != 0);
}

TEST (fire193a_lights_on_change_again_after_a_replug_and_out_at_the_end)
{
    using namespace fire193a;
    Bench b;
    b.show();
    CHECK (b.sent.back().size() == 7 + 64 * 4 + 1 && b.sent.back()[3] == 0x43 && b.sent.back()[4] == 0x65); // every pad once
    CHECK (b.light[0x1B] == 1 && b.light[0x2C] == 3 && b.light[0x2D] == 1); // knobs: channel; STEP bright, NOTE dull
    // only what may be lit is ever sent: lights and the pads' message, nothing else
    for (const auto& m : b.sent)
        CHECK ((m.size() == 3 && m[0] == 0xB0) || (m[0] == 0xF0 && m[1] == 0x47 && m[2] == 0x7F && m[3] == 0x43 && m[4] == 0x65 && m.back() == 0xF7));
    b.sent.clear();
    b.show();
    CHECK (b.sent.empty()); // nothing changed, nothing sent
    b.press (Bench::pad (0, 0));
    b.show (true); // the device has not taken the last messages: later, with the newest state
    CHECK (b.sent.empty());
    b.show();
    CHECK (b.sent.size() == 1 && b.sent[0].size() == 7 + 4 + 1); // one pad
    // pulled out and put back
    const auto all = b.light.size();
    b.sent.clear();
    b.fire.begin();
    b.show();
    CHECK (b.sent.size() == all + 1 && b.sent.back().size() == 7 + 64 * 4 + 1);
    // another project: only what differs, no old colour stays
    b.sent.clear();
    b.lynx.rows[0][0] = false;
    b.lynx.where = 9;
    b.show();
    CHECK (b.sent.size() == 1 && b.sent[0].size() == 7 + 4 + 1);
    // quit, or the mode switched off
    b.sent.clear();
    b.fire.close ([&] (const std::uint8_t* m, std::size_t n) { b.take (m, n); });
    for (const auto& [number, value] : b.light)
        CHECK (value == 0);
    const auto& out = b.sent.back();
    CHECK (out.size() == 7 + 64 * 4 + 1);
    for (std::size_t i = 7; i + 4 < out.size(); i += 4)
        CHECK (out[i + 1] == 0 && out[i + 2] == 0 && out[i + 3] == 0);
}

TEST (fire193a_note_pads_sound_without_waiting_for_the_window)
{
    using namespace fire193a;
    Bench b;
    const auto keys = b.fire.keys();
    b.show();
    CHECK (keys->message (0, Bench::pad (3, 0), 90).starts == PadKeys::none); // STEP: nothing to play
    b.press (noteB);
    // the MIDI thread's side: the pad plays at once, at the fixed velocity, and ends what it began, whatever changed meanwhile
    auto now = keys->message (0, Bench::pad (3, 0), 40);
    CHECK (now.ends == PadKeys::none && now.starts == 48 && now.velocity == 100);
    b.press (gridR);
    now = keys->message (0, Bench::pad (3, 0), 0);
    CHECK (now.ends == 48 && now.starts == PadKeys::none);
    CHECK (keys->message (0, Bench::pad (3, 0), 0).ends == PadKeys::none);
    b.with (shiftB, stepB);
    CHECK (keys->message (0, Bench::pad (3, 1), 40).velocity == 40);
    // the window's side then only lights the pad, and does not play it again
    const std::uint8_t down[] { 0x90, (std::uint8_t) Bench::pad (3, 1), 40 };
    b.fire.input (down, 3, b.lynx, true);
    CHECK (b.lynx.said().empty() && b.look (3, 1).red == b.look (3, 1).blue && b.look (3, 1).red > b.look (3, 2).red);
    // the device goes with the pad down: the note ends, once
    b.fire.letGo (b.lynx);
    CHECK (b.lynx.said() == "note off 62 0.000" && keys->message (0, Bench::pad (3, 1), 0).ends == PadKeys::none);
    CHECK (keys->message (0, Bench::pad (3, 1), 40).starts == PadKeys::none); // (nothing starts on a device that is gone)
    keys->open();
    // DRUM: the drum channel's pads, or a pad per channel; switched off, nothing plays any more
    b.press (drumB);
    b.press (gridL);
    CHECK (keys->message (0, Bench::pad (3, 2), 90).starts == 38);
    b.press (selectB);
    b.turn (selectTurn, 1);
    now = keys->message (0, Bench::pad (3, 2), 0);
    CHECK (now.ends == 38 && keys->message (0, Bench::pad (0, 3), 90).starts == PadKeys::channel + 3);
    b.fire.close ([] (const std::uint8_t*, std::size_t) {});
    CHECK (keys->message (0, Bench::pad (0, 4), 90).starts == PadKeys::none);
}

TEST (fire193a_a_held_round_button_sets_the_rows_loop)
{
    using namespace fire193a;
    Bench b;
    const std::string mute = "channel mute 3 on; channel mute 3 off; ";
    b.down (round1 + 3);
    b.turn (selectTurn, -2);
    b.up (round1 + 3);
    CHECK (b.lynx.said() == mute + "loop 3 after 6"); // (it repeated after 8) and is not muted
    b.down (round1 + 3);
    b.press (Bench::pad (0, 3));
    b.press (Bench::pad (0, 15));
    b.press (selectB);
    b.up (round1 + 3);
    CHECK (b.lynx.said() == mute + "loop 3 after 4; loop 3 after 0; burn 3");
    // let go: pads are steps, SELECT moves the rows, and a melody's loop is not written out
    b.press (Bench::pad (0, 3));
    b.turn (selectTurn, 1);
    CHECK (b.lynx.said() == "on 0/3" && b.fire.firstRow() == 1);
    b.turn (selectTurn, -1);
    b.down (round1 + 2);
    b.press (selectB);
    b.up (round1 + 2);
    CHECK (b.lynx.said() == "channel mute 2 on; channel mute 2 off");
    // ALT + GRID: LYNX's windows
    b.with (altB, gridR);
    b.with (altB, gridL);
    CHECK (b.lynx.said() == "extra 6; extra 5" && b.fire.firstStep() == 0);
}

TEST (fire193a_no_note_hangs_when_the_pads_change_under_the_finger)
{
    using namespace fire193a;
    // every way the pads can change while one is held: what the MIDI thread started ends exactly once
    const std::vector<std::pair<const char*, std::function<void (Bench&)>>> changes {
        { "step", [] (Bench& b) { b.press (stepB); } },
        { "drum", [] (Bench& b) { b.press (drumB); } },
        { "perform", [] (Bench& b) { b.press (performB); } },
        { "octave", [] (Bench& b) { b.press (gridR); } },
        { "layout", [] (Bench& b) { b.press (selectB); b.turn (selectTurn, 1); } },
        { "accent", [] (Bench& b) { b.with (shiftB, stepB); } },
        { "channel", [] (Bench& b) { b.lynx.selectChannel (1); b.show(); } },
    };
    for (const auto start : { noteB, drumB })
        for (const auto& [name, change] : changes)
        {
            Bench b;
            const auto keys = b.fire.keys();
            b.press (start);
            b.lynx.said();
            const auto pad = Bench::pad (3, 1);
            const auto began = keys->message (0, pad, 90);
            const std::uint8_t down[] { 0x90, (std::uint8_t) pad, 90 }, up[] { 0x80, (std::uint8_t) pad, 0 };
            b.fire.input (down, 3, b.lynx, true);
            change (b);
            const auto ended = keys->message (0, pad, 0);
            b.lynx.said();
            b.fire.input (up, 3, b.lynx, false);
            const auto afterwards = b.lynx.said();
            if (! (began.starts != PadKeys::none && ended.ends == began.starts && afterwards.find ("note") == std::string::npos))
                std::printf ("%s: %d, %d, %s\n", name, began.starts, ended.ends, afterwards.c_str());
            CHECK (began.starts != PadKeys::none && ended.ends == began.starts && ended.starts == PadKeys::none);
            CHECK (afterwards.find ("note") == std::string::npos && keys->message (0, pad, 0).ends == PadKeys::none);
        }
}

TEST (fire193a_pads_played_while_the_window_changes_them)
{
    using namespace fire193a;
    // the two threads at once (the round's ThreadSanitizer build runs this too): every note that starts ends once, and after the
    // device is closed nothing sounds
    PadKeys keys (100);
    std::array<std::atomic<int>, 512> sounding {};
    std::atomic<bool> go { true };
    std::atomic<int> began { 0 };
    std::thread midi ([&] {
        for (int i = 0; go.load(); ++i)
        {
            const auto now = keys.message (0, 54 + i % 64, i % 3 == 0 ? 0 : 1 + i % 127);
            if (now.ends != PadKeys::none)
                sounding[(std::size_t) now.ends].fetch_sub (1);
            if (now.starts != PadKeys::none)
                sounding[(std::size_t) now.starts].fetch_add (1), began.fetch_add (1);
        }
    });
    for (int round = 0; round < 400 || began.load() < 1000; ++round)
    {
        for (int i = 0; i < 64; ++i)
            keys.set (0, 54 + i, round % 5 == 4 ? PadKeys::none : round % 2 == 0 ? 36 + (i + round) % 80 : PadKeys::channel + i);
        keys.setVelocity (round % 3 == 0 ? 0 : 100);
        if (round % 50 == 49)
        {
            keys.close ([&] (int what) { sounding[(std::size_t) what].fetch_sub (1); });
            keys.open();
        }
    }
    keys.close ([&] (int what) { sounding[(std::size_t) what].fetch_sub (1); });
    go = false;
    midi.join();
    CHECK (std::all_of (sounding.begin(), sounding.end(), [] (const std::atomic<int>& n) { return n.load() == 0; }));
}
