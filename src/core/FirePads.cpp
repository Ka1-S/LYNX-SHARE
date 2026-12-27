#include "core/FirePads.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace lynx::fire
{
using controller::ClipState;
using controller::Command;
using controller::Param;
using controller::Surface;
using Row = Surface::PadRow;

namespace
{
// The buttons' notes; a button's light is the controller of the same number (SEGGER's description).
enum Button : int
{
    selectPress = 0x19, knobBank = 0x1A, patternUp = 0x1F, patternDown = 0x20, browser = 0x21, gridLeft = 0x22, gridRight = 0x23,
    round1 = 0x24, stepMode = 0x2C, noteMode = 0x2D, drumMode = 0x2E, performMode = 0x2F, shiftButton = 0x30, altButton = 0x31,
    patternSong = 0x32, play = 0x33, stopButton = 0x34, record = 0x35
};
constexpr int firstTouch = 0x10, firstKnob = 0x10, selectTurn = 0x76; // (a knob's touch: a note; its turn: a controller)
constexpr int bankLights = 0x1B, rowLights = 0x28;
constexpr int litNumbers[] = { bankLights, patternUp, patternDown, browser, gridLeft, gridRight, round1, round1 + 1, round1 + 2, round1 + 3,
                               rowLights, rowLights + 1, rowLights + 2, rowLights + 3, stepMode, noteMode, drumMode, performMode, shiftButton,
                               altButton, patternSong, play, stopButton, record };
// Light values. Buttons of one colour: 0, dull, bright; of two: the first one dull, the second dull, the first bright, the second bright
// (yellow / red, yellow / green; the small ones beside the rows red / green).
constexpr int off = 0, dull = 1, bright = 2, firstDull = 1, secondDull = 2, firstBright = 3, secondBright = 4;

constexpr float perTick = 1.0f / 128.0f;
constexpr int plainVelocity = 100;
constexpr int middleC = 60;

Colour of (std::uint32_t argb) noexcept { return { (std::uint8_t) (argb >> 16), (std::uint8_t) (argb >> 8), (std::uint8_t) argb }; }
Colour scaled (Colour c, float f) noexcept
{
    const auto one = [f] (std::uint8_t v) { return (std::uint8_t) std::clamp ((int) std::lround ((float) v * f), 0, 255); };
    return { one (c.red), one (c.green), one (c.blue) };
}
constexpr Colour white { 255, 255, 255 }, grey { 40, 40, 40 }, dark {};

// The step a row's step plays: after the loop point it is a repeat.
int sourceStep (const Row& row, int step) noexcept { return row.loop > 0 && step >= row.loop && step < row.steps ? step % row.loop : step; }
} // namespace

FirePads::FirePads() { sent.fill (-1); }

void FirePads::begin()
{
    lights.forget();
    sent.fill (-1);
    looks = 0;
}

// --- keys -------------------------------------------------------------------------------------------------------------
int FirePads::noteOf (int pad) const noexcept
{
    const auto row = pad / padColumns, column = pad % padColumns;
    auto key = -1;
    if (noteLayout == 1)
        key = middleC - 12 + (padRows - 1 - row) * 5 + column;
    else
    {
        // two keyboards one above the other: the lower row of each has the white keys, the upper one the black keys between them
        static constexpr int whites[] = { 0, 2, 4, 5, 7, 9, 11 };
        const auto base = row >= 2 ? middleC - 12 : middleC + 12;
        const auto whiteKey = base + whites[column % 7] + 12 * (column / 7);
        if (row % 2 != 0)
            key = whiteKey;
        else if (const auto degree = column % 7; column > 0 && degree != 0 && degree != 3)
            key = whiteKey - 1;
    }
    key = key < 0 ? -1 : key + transpose;
    return key >= 0 && key < 128 ? key : -1;
}

// --- input ------------------------------------------------------------------------------------------------------------
void FirePads::checkPlace (Surface& s)
{
    s.lookAgain();
    if (s.place() == place)
        return;
    place = s.place();
    roundHeld = -1;
    for (auto it = held.begin(); it != held.end();) // a step held in another pattern or project is not this one's
        it = it->second.kind == Held::Kind::step ? held.erase (it) : std::next (it);
}

void FirePads::input (const std::uint8_t* bytes, std::size_t size, Surface& s, bool alreadyPlayed)
{
    if (bytes == nullptr || size < 3)
        return;
    checkPlace (s);
    const auto number = bytes[1] & 0x7F, value = bytes[2] & 0x7F;
    if ((bytes[0] & 0xF0) == 0xB0)
    {
        const auto ticks = value < 64 ? value : value - 128;
        if (ticks == 0)
            return;
        if (number == selectTurn)
            select (ticks, s);
        else if (number >= firstKnob && number < firstKnob + 4)
            knob (number - firstKnob, ticks, s);
        publish (s); // (another layout of the pads)
        return;
    }
    const auto down = (bytes[0] & 0xF0) == 0x90 && value > 0;
    if (number >= firstPadNote && number < firstPadNote + pads)
        pad (number - firstPadNote, down, value, s, alreadyPlayed);
    else if (number < firstTouch || number >= firstTouch + 4) // (a touched knob: nothing until there is a display)
        button (number, down, s);
    publish (s);
}

int FirePads::plays (int index, const Surface& s) const
{
    using controller::PadKeys;
    if (now == Mode::note)
        return noteOf (index);
    if (now != Mode::drum)
        return PadKeys::none;
    if (drumLayout == 1)
        return index < s.channels() ? PadKeys::channel + index : PadKeys::none;
    // the channel's pads as squares of 4 x 4 from the bottom left, the second bank beside the first
    const auto line = index / padColumns, column = index % padColumns;
    const auto key = s.drumNote ((column / 4) * 16 + (padRows - 1 - line) * 4 + column % 4);
    return key >= 0 && key + transpose >= 0 && key + transpose < 128 ? key + transpose : PadKeys::none;
}

void FirePads::publish (const Surface& s)
{
    padKeys->setVelocity (accent ? 0 : plainVelocity);
    for (int i = 0; i < pads; ++i)
        padKeys->set (0, firstPadNote + i, plays (i, s));
}

void FirePads::letGo (Surface& s)
{
    checkPlace (s);
    for (auto& [index, h] : held)
        if (h.kind != Held::Kind::step) // (a step stays as it is: the pad was not released)
            release (index, h, s);
    held.clear();
    roundHeld = -1;
    padKeys->close ([&s] (int what) {
        if (what >= controller::PadKeys::channel)
            s.playChannel (what - controller::PadKeys::channel, 0.0f, false);
        else
            s.playNote (what, 0.0f, false);
    });
    shift = alt = false;
}

void FirePads::useRound (Surface& s)
{
    if (! std::exchange (roundUsed, true))
        s.setChannelMuted (roundHeld, ! s.channelMuted (roundHeld));
}

void FirePads::setMode (Mode m, Surface& s)
{
    roundHeld = -1;
    now = m;
    routing = overview = false;
    if (m == Mode::perform && s.clips() == Surface::Clips::none)
        s.sayNoClips();
}

void FirePads::button (int note, bool down, Surface& s)
{
    if (note == shiftButton)
        shift = down;
    if (note == altButton)
        alt = down;
    const auto rows = s.channels();
    if (! down)
    {
        if (note >= round1 && note < round1 + padRows)
            roundHeld = -1;
        return;
    }
    switch (note)
    {
        case stepMode: shift ? (void) (accent = ! accent) : setMode (Mode::step, s); break;
        case noteMode: shift ? s.extra (Surface::Extra::snap) : setMode (Mode::note, s); break;
        case drumMode: shift ? s.command (Command::tapTempo) : setMode (Mode::drum, s); break;
        case performMode:
            if (shift && now == Mode::perform)
                overview = ! overview;
            else
                setMode (Mode::perform, s);
            looks = 0;
            break;
        case patternSong: s.command (shift ? Command::metronome : Command::loop); break;
        case play: shift ? s.extra (Surface::Extra::waitForInput) : s.command (Command::play); break;
        case stopButton: shift ? s.extra (Surface::Extra::countIn) : s.command (Command::stop); break;
        case record: shift ? s.extra (Surface::Extra::loopRecord) : s.command (Command::record); break;
        case browser: shift ? s.command (Command::undo) : s.extra (Surface::Extra::browser); break;
        case knobBank:
            if (shift)
                bank = bank == Knobs::channel ? Knobs::mixer : Knobs::channel;
            else if (alt)
                bank = bank == Knobs::user1 ? Knobs::user2 : Knobs::user1;
            else
                bank = (Knobs) (((int) bank + 1) % 4);
            break;
        case selectPress:
            if (roundHeld >= 0 && roundHeld < rows)
            {
                useRound (s);
                if (s.padRow (roundHeld, 0).kind == Row::Kind::steps)
                    s.burnLoop (roundHeld);
            }
            else if (now != Mode::perform)
                routing = ! routing;
            break;
        case patternUp: case patternDown:
        {
            const auto direction = note == patternUp ? -1 : 1;
            if (now != Mode::perform)
                s.command (direction < 0 ? Command::previousPattern : Command::nextPattern);
            else
            {
                const auto grid = s.clips() == Surface::Clips::grid;
                auto& first = grid ? scene0 : listRow0;
                first = std::clamp (first + direction * (shift ? 1 : padRows), 0, std::max (0, (grid ? s.clipScenes() : s.listTracks()) - 1));
            }
            break;
        }
        case gridLeft: alt ? s.extra (Surface::Extra::previousWindow) : moveAcross (-1, s); break;
        case gridRight: alt ? s.extra (Surface::Extra::nextWindow) : moveAcross (1, s); break;
        default:
            if (const auto line = note - round1; line >= 0 && line < padRows)
            {
                if (now == Mode::perform)
                {
                    if (s.clips() == Surface::Clips::grid)
                    {
                        if (scene0 + line < s.clipScenes())
                            s.launchScene (scene0 + line);
                    }
                    else if (s.clips() == Surface::Clips::playlist && listRow0 + line < s.listTracks())
                        s.stopListTrack (listRow0 + line);
                }
                else if (const auto channel = row0 + line; channel < rows)
                {
                    if (alt)
                    {
                        if (now != Mode::step && s.busy())
                            s.command (Command::stop);
                        s.selectChannel (channel);
                    }
                    else if (shift)
                        s.soloChannel (channel);
                    else
                    {
                        s.setChannelMuted (channel, ! s.channelMuted (channel));
                        if (now == Mode::step)
                        {
                            roundHeld = channel;
                            roundUsed = false;
                        }
                    }
                }
            }
            break;
    }
}

void FirePads::moveAcross (int direction, Surface& s)
{
    switch (now)
    {
        case Mode::step:
        {
            auto steps = 0;
            auto grows = false;
            for (int i = 0; i < padRows; ++i)
                if (const auto row = s.padRow (row0 + i, step0); row.kind != Row::Kind::none)
                {
                    steps = std::max (steps, row.steps);
                    grows = grows || row.grows;
                }
            const auto last = std::max (0, steps - (grows ? 1 : padColumns)); // (a set length: its last step at the right end)
            step0 = std::clamp (step0 + direction * (shift ? 1 : 4), 0, std::max (step0, last));
            if (direction > 0)
                step0 = std::min (step0, last);
            break;
        }
        case Mode::note: case Mode::drum: transpose = std::clamp (transpose + direction * (shift ? 1 : 12), -48, 48); break;
        case Mode::perform:
        {
            const auto grid = s.clips() == Surface::Clips::grid;
            auto last = 0;
            if (grid)
                last = std::max (0, s.clipTracks() - 1);
            else
                for (int i = 0; i < padRows; ++i)
                    last = std::max (last, s.listClips (listRow0 + i) - 1);
            auto& first = grid ? track0 : column0;
            first = std::clamp (first + direction * (shift ? 1 : padColumns), 0, last);
            break;
        }
    }
}

void FirePads::pad (int index, bool down, int velocity, Surface& s, bool alreadyPlayed)
{
    if (const auto it = held.find (index); it != held.end())
    {
        const auto was = it->second;
        held.erase (it);
        release (index, was, s);
    }
    if (! down)
        return;
    const auto line = index / padColumns, column = index % padColumns;
    // (SEGGER found the pads' velocity hard to play with: fixed, or with Accent on the pad's own)
    const auto loud = (float) (accent ? velocity : plainVelocity) / 127.0f;
    if (alreadyPlayed)
    {
        held[index].kind = Held::Kind::light; // (also when another mode was chosen just before)
        return;
    }
    Held h;
    switch (now)
    {
        case Mode::step:
        {
            const auto channel = row0 + line, step = step0 + column;
            if (roundHeld >= 0 && roundHeld < s.channels())
            {
                useRound (s);
                s.loopRow (roundHeld, column == padColumns - 1 ? 0 : step + 1);
                break;
            }
            const auto row = channel < s.channels() ? s.padRow (channel, step0) : Row {};
            if (row.kind == Row::Kind::notes)
                s.selectChannel (channel); // (a melody: never changed from here)
            else if (row.kind == Row::Kind::steps && (step < row.steps || row.grows))
            {
                h = { Held::Kind::step, channel, sourceStep (row, step) };
                if (! row.on[(std::size_t) column])
                {
                    s.setPadStep (channel, h.b, true);
                    h.added = true;
                }
            }
            break;
        }
        case Mode::note: case Mode::drum: // (chosen just before this press: the MIDI thread did not know yet)
            if (const auto what = plays (index, s); what >= controller::PadKeys::channel)
            {
                h = { Held::Kind::channel, what - controller::PadKeys::channel };
                s.playChannel (h.a, loud, true);
            }
            else if (what != controller::PadKeys::none)
            {
                h = { Held::Kind::key, what };
                s.playNote (what, loud, true);
            }
            break;
        case Mode::perform:
        {
            const auto clips = s.clips();
            const auto grid = clips == Surface::Clips::grid;
            if (clips == Surface::Clips::none)
                s.sayNoClips();
            else if (overview)
            {
                (grid ? track0 : column0) = column * padColumns;
                (grid ? scene0 : listRow0) = line * padRows;
                overview = false;
            }
            else if (grid)
            {
                const auto track = track0 + column, scene = scene0 + line;
                if (scene >= s.clipScenes() || track >= s.clipTracks())
                    break;
                if (alt)
                    s.launchScene (scene);
                else
                {
                    s.launchClip (track, scene, true);
                    h = { Held::Kind::gridClip, track, scene };
                }
            }
            else if (const auto track = listRow0 + line, at = column0 + column; track < s.listTracks() && at < s.listClips (track))
            {
                s.playListClip (track, at, true, alt);
                h = { Held::Kind::listClip, track, at };
            }
            break;
        }
    }
    held[index] = h;
}

void FirePads::release (int, const Held& h, Surface& s)
{
    switch (h.kind)
    {
        case Held::Kind::nothing: case Held::Kind::light: break;
        case Held::Kind::step:
            if (! h.added && ! h.turned)
            {
                // (the row as it is now: since the press it may have become a melody or been deleted)
                const auto row = h.a < s.channels() ? s.padRow (h.a, h.b) : Row {};
                if (row.kind == Row::Kind::steps && row.on[0])
                    s.setPadStep (h.a, h.b, false);
            }
            break;
        case Held::Kind::key: s.playNote (h.a, 0.0f, false); break;
        case Held::Kind::channel: s.playChannel (h.a, 0.0f, false); break;
        case Held::Kind::gridClip: s.launchClip (h.a, h.b, false); break;
        case Held::Kind::listClip: s.playListClip (h.a, h.b, false, false); break;
    }
}

void FirePads::knob (int index, int ticks, Surface& s)
{
    const auto change = (float) ticks * perTick;
    if (alt)
    {
        if (index == 0)
            brightness = std::clamp (brightness + change, 0.1f, 1.0f);
        else if (index == 1)
            saturation = std::clamp (saturation + change, 0.0f, 1.0f);
        return;
    }
    if (now == Mode::step)
    {
        auto any = false;
        for (auto& [pad, h] : held)
            if (h.kind == Held::Kind::step && h.a < s.channels() && s.padRow (h.a, h.b).kind == Row::Kind::steps)
            {
                s.turnStep (h.a, h.b, (Surface::StepValue) index, change);
                h.turned = any = true;
            }
        if (any)
            return;
    }
    const auto add = [change] (float v) { return std::clamp (v + change, 0.0f, 1.0f); };
    if (bank == Knobs::channel)
    {
        const auto c = s.selectedChannel();
        if (c < 0 || c >= s.channels())
            return;
        if (index < 2)
            s.setChannelValue (c, (Param) index, add (s.channelValue (c, (Param) index)));
        else
        {
            const auto t = index == 2 ? Surface::Tone::modX : Surface::Tone::modY;
            s.setTone (t, c, add (s.tone (t, c)));
        }
    }
    else if (bank == Knobs::mixer)
    {
        const auto track = s.selectedMixerTrack();
        if (track < 0 || track >= s.mixerTracks())
            return;
        if (index < 2)
            s.setMixerValue (track, (Param) index, add (s.mixerValue (track, (Param) index)));
        else
        {
            const auto t = index == 2 ? Surface::Tone::low : Surface::Tone::high;
            s.setTone (t, track, add (s.tone (t, track)));
        }
    }
    else if (const auto p = index + (bank == Knobs::user2 ? 4 : 0); p < s.pluginParams())
        s.setPluginParam (p, add (s.pluginParam (p)));
}

void FirePads::select (int ticks, Surface& s)
{
    const auto step = ticks > 0 ? 1 : -1; // (a detent; a fast turn sends more at once)
    const auto rows = s.channels();
    if (roundHeld >= 0 && roundHeld < rows)
    {
        useRound (s);
        const auto row = s.padRow (roundHeld, 0);
        const auto steps = (row.loop > 0 ? row.loop : row.steps) + ticks;
        s.loopRow (roundHeld, steps >= row.steps ? 0 : std::max (1, steps));
    }
    else if (shift)
    {
        if (const auto tracks = s.mixerTracks(); tracks > 0)
            s.selectMixerTrack (std::clamp (s.selectedMixerTrack() + ticks, 0, tracks - 1));
    }
    else if (now == Mode::perform)
    {
        const auto grid = s.clips() == Surface::Clips::grid;
        auto& first = grid ? scene0 : listRow0;
        first = std::clamp (first + ticks, 0, std::max (0, (grid ? s.clipScenes() : s.listTracks()) - 1));
    }
    else if (alt)
    {
        if (rows <= 0)
            return;
        const auto c = std::clamp (s.selectedChannel() + ticks, 0, rows - 1);
        s.selectChannel (c);
        row0 = std::clamp (row0, std::max (0, c - padRows + 1), c); // (its row comes into view)
    }
    else if (routing && now == Mode::step)
        s.routeChannel (s.selectedChannel(), ticks);
    else if (routing && now == Mode::note)
        noteLayout = std::clamp (noteLayout + step, 0, 1);
    else if (routing)
        drumLayout = std::clamp (drumLayout + step, 0, 1);
    else
        row0 = std::clamp (row0 + ticks, 0, std::max (0, rows - padRows));
}

// --- lights -----------------------------------------------------------------------------------------------------------
Colour FirePads::tuned (Colour c) const noexcept
{
    const auto mean = ((float) c.red + (float) c.green + (float) c.blue) / 3.0f;
    const auto one = [&] (std::uint8_t v) {
        return (std::uint8_t) std::clamp ((int) std::lround ((mean + ((float) v - mean) * saturation) * brightness), 0, 255);
    };
    return { one (c.red), one (c.green), one (c.blue) };
}

void FirePads::drawSteps (const Surface& s)
{
    for (int line = 0; line < padRows; ++line)
    {
        const auto channel = row0 + line;
        const auto row = channel < s.channels() ? s.padRow (channel, step0) : Row {};
        if (row.kind == Row::Kind::none)
            continue;
        const auto colour = of (row.colour);
        for (int column = 0; column < padColumns; ++column)
        {
            const auto step = step0 + column;
            const auto on = row.on[(std::size_t) column];
            auto c = dark;
            if (step >= row.steps)
                c = row.kind == Row::Kind::steps && row.grows ? scaled (colour, 0.03f) : dark;
            else if (row.kind == Row::Kind::notes)
                c = on ? scaled (white, 0.45f) : grey;
            else if (on)
                c = sourceStep (row, step) != step ? scaled (colour, 0.45f) : colour;
            else
                c = scaled (colour, (step / 4) % 2 == 0 ? 0.14f : 0.08f); // (the beats stand apart)
            if (step == row.playing && step < row.steps)
                c = on ? white : scaled (white, 0.3f);
            look[(std::size_t) (line * padColumns + column)] = c;
        }
    }
}

void FirePads::drawClips (const Surface& s)
{
    const auto clips = s.clips();
    if (clips == Surface::Clips::none)
        return; // (dark)
    const auto grid = clips == Surface::Clips::grid;
    const auto at = [&] (int down, int across) {
        if (grid)
            return down < s.clipScenes() && across < s.clipTracks() ? s.clipState (across, down) : ClipState::empty;
        return down < s.listTracks() && across < s.listClips (down) ? s.listClip (down, across) : ClipState::empty;
    };
    static constexpr Colour colours[] = { dark, { 90, 60, 0 }, { 255, 160, 0 }, { 0, 255, 40 }, { 255, 0, 0 } }; // (by ClipState)
    if (overview)
    {
        if (looks++ % 15 == 0) // (64 fields of 64 clips: twice a second)
            for (int i = 0; i < pads; ++i)
            {
                auto most = ClipState::empty;
                for (int k = 0; k < pads && most < ClipState::playing; ++k)
                    most = std::max (most, at (i / padColumns * padRows + k / padColumns, i % padColumns * padColumns + k % padColumns));
                seen[(std::size_t) i] = most;
            }
        for (int i = 0; i < pads; ++i)
            look[(std::size_t) i] = colours[(int) seen[(std::size_t) i]];
        const auto here = (grid ? scene0 : listRow0) / padRows * padColumns + (grid ? track0 : column0) / padColumns;
        if (here < pads && look[(std::size_t) here] == dark)
            look[(std::size_t) here] = grey;
        return;
    }
    for (int i = 0; i < pads; ++i)
        look[(std::size_t) i] = colours[(int) at ((grid ? scene0 : listRow0) + i / padColumns, (grid ? track0 : column0) + i % padColumns)];
}

void FirePads::draw (const Surface& s)
{
    look.fill (dark);
    switch (now)
    {
        case Mode::step: drawSteps (s); break;
        case Mode::note:
            for (int i = 0; i < pads; ++i)
                if (const auto key = noteOf (i); key >= 0)
                {
                    static constexpr bool black[] = { false, true, false, true, false, false, true, false, true, false, true, false };
                    look[(std::size_t) i] = key % 12 == 0 ? Colour { 255, 40, 40 } : black[key % 12] ? Colour { 0, 30, 90 } : scaled (white, 0.35f);
                }
            break;
        case Mode::drum:
            for (int i = 0; i < pads; ++i)
            {
                const auto column = i % padColumns;
                if (drumLayout == 1)
                    look[(std::size_t) i] = i < s.channels() ? scaled (of (s.padRow (i, 0).colour), 0.5f) : dark;
                else if (plays (i, s) != controller::PadKeys::none)
                    look[(std::size_t) i] = (column / 4) % 2 == 0 ? Colour { 150, 60, 0 } : Colour { 0, 70, 150 };
            }
            break;
        case Mode::perform: drawClips (s); break;
    }
    for (const auto& [index, h] : held)
        if (h.kind != Held::Kind::nothing && h.kind != Held::Kind::step && now != Mode::perform)
            look[(std::size_t) index] = white;
    for (int i = 0; i < pads; ++i)
        look[(std::size_t) i] = s.noteLinkedByHand (firstPadNote + i, 0) ? dark : tuned (look[(std::size_t) i]);
}

int FirePads::light (int number, const Surface& s) const
{
    using Extra = Surface::Extra;
    if (number == bankLights)
        return 1 + (int) bank;
    if (number >= round1 && number < round1 + padRows)
    {
        const auto line = number - round1;
        if (now != Mode::perform)
            return row0 + line < s.channels() ? (s.channelMuted (row0 + line) ? off : bright) : off;
        const auto clips = s.clips();
        return (clips == Surface::Clips::grid && scene0 + line < s.clipScenes()) || (clips == Surface::Clips::playlist && listRow0 + line < s.listTracks())
                   ? dull
                   : off;
    }
    if (number >= rowLights && number < rowLights + padRows)
        return now != Mode::perform && row0 + number - rowLights == s.selectedChannel() ? secondBright : off;
    const auto modeLight = [&] (Mode m) { return now == m ? firstBright : firstDull; };
    switch (number)
    {
        // with SHIFT held: whether the button's other function is on
        case stepMode: return shift ? (accent ? secondBright : off) : modeLight (Mode::step);
        case noteMode: return shift ? (s.extraOn (Extra::snap) ? secondBright : off) : modeLight (Mode::note);
        case drumMode: return shift ? firstDull : modeLight (Mode::drum);
        case performMode: return shift ? (overview ? secondBright : off) : modeLight (Mode::perform);
        case patternSong: return shift ? (s.lit (Command::metronome) ? secondBright : off) : s.lit (Command::loop) ? firstBright : secondBright;
        case play: return shift ? (s.extraOn (Extra::waitForInput) ? firstBright : off) : s.lit (Command::play) ? secondBright : secondDull;
        case stopButton: return shift ? (s.extraOn (Extra::countIn) ? bright : off) : s.lit (Command::play) ? dull : bright;
        case record: return shift ? (s.extraOn (Extra::loopRecord) ? firstBright : off) : s.lit (Command::record) ? secondBright : secondDull;
        case shiftButton: return shift ? firstBright : off;
        case altButton: return alt ? bright : off;
        case browser: return s.extraOn (Extra::browser) ? bright : dull;
        default: return dull; // (the arrows)
    }
}

void FirePads::refresh (const Surface& s, const controller::Send& send, bool busy, double nowMs)
{
    if (busy)
        return; // (what is new by then goes out once the device has taken the last messages)
    s.lookAgain();
    row0 = std::clamp (row0, 0, std::max (0, s.channels() - 1));
    for (const auto number : litNumbers)
    {
        const auto v = number != bankLights && s.noteLinkedByHand (number, 0) ? off : light (number, s);
        if (auto& was = sent[(std::size_t) number]; was != v)
        {
            was = v;
            const std::uint8_t bytes[] { 0xB0, (std::uint8_t) number, (std::uint8_t) v };
            send (bytes, sizeof (bytes));
        }
    }
    publish (s);
    draw (s);
    for (int i = 0; i < pads; ++i)
        lights.set (i, look[(std::size_t) i]);
    if (const auto message = lights.next (nowMs, false); ! message.empty())
        send (message.data(), message.size());
}

void FirePads::close (const controller::Send& send)
{
    for (int i = 0; i < pads; ++i)
        padKeys->set (0, firstPadNote + i, controller::PadKeys::none);
    for (const auto number : litNumbers)
    {
        const std::uint8_t bytes[] { 0xB0, (std::uint8_t) number, 0 };
        send (bytes, sizeof (bytes));
    }
    lights.clear();
    lights.forget();
    if (const auto message = lights.next (0.0, false); ! message.empty())
        send (message.data(), message.size());
    begin();
}
} // namespace lynx::fire
