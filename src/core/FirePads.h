#pragma once

// What the pads, buttons and knobs of an Akai Fire do in LYNX (issue #380, round 193a). The messages are in core/AkaiFire.h.
//
// Sources. Which note or controller a pad, button or knob sends and what lights it: SEGGER's published description (named in
// AkaiFire.h). What it does: Image-Line's own list of the Fire's functions in FL Studio ("AKAI FL Studio Fire", forum.image-line.com
// viewtopic.php?t=191060), because its users come from FL; where LYNX has no such function or none that fits, the comment says what it
// does instead. Not tried on a device yet.
//
// Four modes (STEP, NOTE, DRUM, PERFORM). Held SHIFT and ALT give a button its other uses.
// STEP: a row of pads is a channel, a pad a step of the current pattern.
//   - A pattern shorter than 16 steps leaves the pads after its end dark. A set length stays: those pads do nothing. An automatic one
//     grows with a step after its end, as in the Channel Rack; those pads glow faintly.
//   - A row that holds a melody (notes that are no steps; the Channel Rack shows a small picture there) is shown white where a note
//     starts and grey elsewhere, and a press only selects its channel: it never adds, changes or deletes a note.
//   - A step is taken away when its pad is released, and only if no knob was turned meanwhile (that edits the step).
// STEP, a round button held (it mutes, and takes that back when it is used for this): SELECT turned sets after how many steps the row
// repeats, pressed writes the repeats out as notes (not in a melody's row: notes after the loop point would go), and a pad sets the
// row to repeat after its step, the last pad of the row not at all.
// What a user linked by hand never arrives here (the engine and Claims give it to the link), and it gets no light.
// No JUCE. Message thread only.

#include <array>
#include <bitset>
#include <map>

#include "core/AkaiFire.h"
#include "core/ControllerSession.h"

namespace lynx::fire
{
class FirePads final : public controller::Pads
{
public:
    enum class Mode : std::uint8_t { step, note, drum, perform };
    enum class Knobs : std::uint8_t { channel, mixer, user1, user2 };

    FirePads();
    void begin() override;
    void input (const std::uint8_t* bytes, std::size_t size, controller::Surface& surface, bool played = false) override;
    std::shared_ptr<controller::PadKeys> keys() const override { return padKeys; }
    void refresh (const controller::Surface& surface, const controller::Send& send, bool busy, double nowMs) override;
    void letGo (controller::Surface& surface) override;
    void close (const controller::Send& send) override;

    Mode mode() const noexcept { return now; }
    Knobs knobs() const noexcept { return bank; }
    int firstRow() const noexcept { return row0; }
    int firstStep() const noexcept { return step0; }
    // the note a pad plays in NOTE (−1: none)
    int noteOf (int pad) const noexcept;
    Colour shown (int pad) const noexcept { return look[(std::size_t) pad]; } // (what refresh drew, for tests)

private:
    struct Held // what a pressed pad began
    {
        enum class Kind : std::uint8_t { nothing, light /* the MIDI thread plays it */, step, key, channel, gridClip, listClip } kind = Kind::nothing;
        int a = 0, b = 0;     // channel and step, key, channel, track and scene, track and column
        bool added = false;   // the press set the step
        bool turned = false;  // a knob edited it
    };
    void button (int note, bool down, controller::Surface& s);
    void pad (int index, bool down, int velocity, controller::Surface& s, bool alreadyPlayed);
    int plays (int index, const controller::Surface& s) const; // as in PadKeys
    void publish (const controller::Surface& s);
    void release (int index, const Held& h, controller::Surface& s);
    void knob (int index, int ticks, controller::Surface& s);
    void select (int ticks, controller::Surface& s);
    void moveAcross (int direction, controller::Surface& s);
    void checkPlace (controller::Surface& s);
    void useRound (controller::Surface& s);
    void setMode (Mode m, controller::Surface& s);
    void draw (const controller::Surface& s);
    void drawSteps (const controller::Surface& s);
    void drawClips (const controller::Surface& s);
    int light (int number, const controller::Surface& s) const;
    Colour tuned (Colour c) const noexcept;

    Mode now = Mode::step;
    Knobs bank = Knobs::channel;
    bool shift = false, alt = false, accent = false, overview = false;
    bool routing = false; // STEP: SELECT chooses the channel's mixer track; NOTE, DRUM: the layout
    int row0 = 0, step0 = 0;
    int transpose = 0;    // NOTE and DRUM, in semitones
    int noteLayout = 0;   // 0 a piano's keys, 1 a fourth per row
    int drumLayout = 0;   // 0 the channel's own pads, 1 a pad per channel
    int track0 = 0, scene0 = 0, listRow0 = 0, column0 = 0;
    float brightness = 0.6f, saturation = 1.0f;
    std::uint64_t place = 0;
    std::map<int, Held> held; // by pad
    std::array<Colour, (std::size_t) pads> look {};
    std::array<int, 128> sent {}; // the light controllers, −1: not sent yet
    PadLights lights;
    std::shared_ptr<controller::PadKeys> padKeys = std::make_shared<controller::PadKeys>();
    int roundHeld = -1;     // STEP: the channel whose round button is down ...
    bool roundUsed = false; // ... and it set the row's loop: then it did not mean Mute
    int looks = 0; // refreshes since the overview was last counted
    std::array<controller::ClipState, (std::size_t) pads> seen {};
};
} // namespace lynx::fire
