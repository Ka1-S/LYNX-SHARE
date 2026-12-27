#include "core/Scheduler.h"
#include "core/ChordLane.h"
#include "core/NoteRepeat.h"
#include "core/ClipEnvelope.h"

#include "core/ClipOps.h"
#include "core/Groove.h"
#include "core/NoteChance.h"
#include "core/NoLength.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace lynx
{
namespace
{
thread_local bool tickFrame = false; // (ScopedTickFrame; blockGrid below)
} // namespace

ScopedTickFrame::ScopedTickFrame (bool on) noexcept : was (tickFrame) { tickFrame = on; }
ScopedTickFrame::~ScopedTickFrame() noexcept { tickFrame = was; }

void EventBuffer::add (const NoteEvent& e) noexcept
{
    if (count < capacity)
        events[(std::size_t) count++] = e;
    else
        ++dropped;
}

void EventBuffer::sortByOffset() noexcept
{
    // "off" before "on" on the same sample, so a repeated note isn't cut; a slide after the "on"s of its sample, so a
    // slide note that starts with a note bends that note (issue #165: FL 2026 glides a note whose slide note starts on
    // the same step; sorted before it, the slide found no sounding voice and the note played flat). A stable insertion
    // sort in place: this runs on the audio thread for every block with events, and std::stable_sort allocates a
    // temporary buffer (round 160); the events arrive nearly in order, so it is close to linear.
    const auto rank = [] (NoteEvent::Type t) { return t == NoteEvent::Type::on ? 1 : t == NoteEvent::Type::slide ? 2 : 0; };
    const auto before = [rank] (const NoteEvent& a, const NoteEvent& b) {
        if (a.sampleOffset != b.sampleOffset)
            return a.sampleOffset < b.sampleOffset;
        return rank (a.type) < rank (b.type);
    };
    for (int i = 1; i < count; ++i)
    {
        const auto e = events[(std::size_t) i];
        auto j = i;
        while (j > 0 && before (e, events[(std::size_t) j - 1]))
        {
            events[(std::size_t) j] = events[(std::size_t) j - 1];
            --j;
        }
        events[(std::size_t) j] = e;
    }
}

namespace
{
// The sample a tick falls on, as FL's sequencer places it: round(position in samples), ties to even (FLEngine
// FUN_00d0ece0: the k-th tick is at round(Σ samples per tick), cvtsd2si; REA_rodada76 §5). Positions within 10⁻⁶ of a
// half are taken as the exact tie the tick arithmetic rounds off.
double flSampleOf (double samples) noexcept
{
    const auto below = std::floor (samples);
    if (std::abs (samples - below - 0.5) < 1.0e-6)
        return std::fmod (below, 2.0) == 0.0 ? below : below + 1.0;
    return std::nearbyint (samples);
}

// Round 190wv (Song::tempoRev 1, a moving tempo held per FL tick): the renderer cuts its blocks where the tempo moves on,
// and such a block starts between two samples of tick / tps's grid (ScopedTickFrame). A tick's sample then counts from the
// block's own start, ties upwards (the same rounding on both sides of a tempo stretch's border: the note on a stretch's
// first tick plays once, in the stretch that holds its sample). A block on a whole sample of tick / tps — every block of
// a song of one tempo, also with a tempo clip that holds it, and tempoRev 0's block-held tempo — keeps FL's ties to even
// (flSampleOf), bit for bit as before (the final gold 32: Thief's flat tempo clip moved its off-grid notes and cuts one
// sample at 183.75 samples per tick). (tickFrame, above)

// The block's first sample on tick / tps's grid: fractional in a tick frame unless within 1e-3 of a whole sample (the
// renderer's position adds up block by block, so a song of one tempo drifts off its whole samples: ~2e-6 samples after
// 4 minutes at 150 BPM, past 1e-6 from ~110 s on. A tick frame's piece that starts that near a whole sample rounds as
// FL's ties to even — the same sample but within 1e-3 of a tie). Worked out once per block and note: the per-event
// rounding below then only tests the flag (the plugin quality gate: nativebench's instruments, +2.8 instr/sample at
// 128 when it tested the tick frame and floor (first) per event)
struct BlockGrid
{
    double first;
    bool fractional;
};

BlockGrid blockGrid (double start, double tps) noexcept
{
    const auto q = start / tps;
    const auto whole = std::nearbyint (q);
    if (tickFrame) [[unlikely]]
        if (std::abs (q - whole) > 1.0e-3)
            return { q, true };
    return { whole, false };
}

// Tick `tick`'s sample in the block that starts at `grid` (blockGrid)
double sampleInBlock (double tick, double tps, const BlockGrid& grid) noexcept
{
    if (grid.fractional) [[unlikely]]
        return std::floor (tick / tps - grid.first + 0.5);
    return flSampleOf (tick / tps) - grid.first;
}

// Emits an event for each repetition of tick `t` (within the pattern) whose sample (FL's rounding) falls in the block
// [start, end).
// `roll` (a note with Chance or a Velocity Range, round 187c): repetition k is pass k of its draw (core/NoteChance.h), so
// the "on" and the "off" of one repetition agree; an "on" takes the drawn velocity.
void emitOccurrences (double t, std::int64_t loopLength, double start, double end, double tps, int numSamples,
                      NoteEvent event, EventBuffer& out, const chance::Roll* roll = nullptr) noexcept
{
    const auto len = (double) loopLength;
    // first repetition k with t + k*len >= start - one sample
    auto k = std::ceil ((start - tps - t) / len);
    auto tick = t + k * len;
    if (tick >= end)
        return; // (most calls: no repetition in this block, nothing to round — round 190wv: the grid only from here)
    const auto grid = blockGrid (start, tps); // the block's first sample (start is a whole sample, but in a tick frame)

    for (; tick < end; tick += len, k += 1.0)
    {
        const auto offset = sampleInBlock (tick, tps, grid);
        if (offset < 0.0 || offset >= (double) numSamples)
            continue;
        event.sampleOffset = (int) offset;
        if (roll != nullptr)
        {
            auto velocity = 0.0f;
            if (! chance::plays (*roll, (std::int64_t) k, velocity))
                continue;
            if (event.type == NoteEvent::Type::on)
                event.velocity = velocity;
        }
        out.add (event);
    }
}

// The pass of a loop of length `len` that tick `at` is in (the chase of a note crossing the start position)
std::int64_t passAt (double at, double len) noexcept { return len > 0.0 ? (std::int64_t) std::floor (at / len) : 0; }
using NoteTiming = PlayedTiming;
NoteTiming noteTiming (const Note& note, float swing, const ChannelDef* c) noexcept { return playedTiming (note, swing, c); }

const ChannelDef* channelOf (const std::vector<ChannelDef>* channels, int channel) noexcept
{
    return channels != nullptr && channel >= 0 && channel < (int) channels->size() ? &(*channels)[(std::size_t) channel] : nullptr;
}

// MPE stage 2 (issue #108, core/NoteCurves.h): the note's expression `rel` ticks into it, as the voice takes it — the
// note's own cents (fine pitch + its pitch curve), Mod X (its timbre curve, else its Mod X) and Mod Y (0.5 + pressure / 2
// from its pressure curve, else its Mod Y)
struct CurveValues
{
    float cents, modX, modY;
};
CurveValues curveValuesAt (const Note& note, double rel) noexcept
{
    const auto& c = *note.curves;
    const auto& pressure = c.lane (NoteCurveLane::pressure);
    return { note.finePitch + c.valueAt (NoteCurveLane::pitch, rel, 0.0f), c.valueAt (NoteCurveLane::timbre, rel, note.modX),
             pressure.empty() ? note.modY : 0.5f + 0.5f * c.valueAt (NoteCurveLane::pressure, rel, 0.0f) };
}

// The voice property changes of a note with moving curves while it sounds in the block: one per moving lane at every
// `step`-th sample of the song's sample grid (64 samples, coarser in long blocks so a block holds at most 16 per lane),
// after the note's first sample and before its last. Live voice properties (NoteEvent::expression) that the renderer
// gives the note's voices (Instrument::noteExpression): native engines move them, a hosted plugin with MPE on sends
// them on the note's member channel. `occurrence` = the note's start in song ticks (this repetition of it).
void emitCurves (const Note& note, double occurrence, std::int64_t length, double startTick, int numSamples, double tps,
                 EventBuffer& out) noexcept
{
    constexpr std::uint8_t propPitch = 1, propModX = 3, propModY = 4; // vfx::Prop
    const auto& c = *note.curves;
    const bool lanes[3] = { c.moves (NoteCurveLane::pitch), c.moves (NoteCurveLane::timbre), c.moves (NoteCurveLane::pressure) };
    if (! lanes[0] && ! lanes[1] && ! lanes[2])
        return;
    const auto first = blockGrid (startTick, tps).first;
    const auto step = std::max (64, (numSamples + 15) / 16);
    const auto from = std::max (0.0, std::floor (occurrence / tps - first) + 1.0);
    const auto to = std::min ((double) numSamples - 1.0, std::ceil (((double) occurrence + (double) length) / tps - first) - 1.0);
    if (to < from)
        return;
    const auto grid = (std::int64_t) std::nearbyint (first);
    auto j = (std::int64_t) from;
    if (const auto r = (grid + j) % step; r != 0)
        j += step - (r < 0 ? r + step : r);
    for (; (double) j <= to; j += step)
    {
        const auto rel = (first + (double) j) * tps - occurrence; // (first = grid but in a tick frame)
        if (rel <= 0.0 || rel >= (double) length)
            continue;
        const auto v = curveValuesAt (note, rel);
        NoteEvent e;
        e.type = NoteEvent::Type::voiceProp;
        e.expression = true;
        e.sampleOffset = (int) j;
        e.channel = note.channel;
        e.key = note.key;
        e.colour = (std::int8_t) (note.colour & 15);
        const float values[3] = { v.cents, v.modX, v.modY };
        const std::uint8_t props[3] = { propPitch, propModX, propModY };
        for (int lane = 0; lane < 3; ++lane)
            if (lanes[lane])
            {
                e.prop = props[lane];
                e.velocity = values[lane];
                out.add (e);
            }
    }
}
} // namespace

// FL's Misc › Time (REA round 146b [EXEC]): Shift delays a channel's notes (on and off), Gate cuts the long ones to its
// length — not the porta notes when Full porta is on.
PlayedTiming playedTiming (const Note& note, float swing, const ChannelDef* c) noexcept
{
    PlayedTiming t;
    t.start = note.start + swingDelay (note.start, swing, c != nullptr ? c->swingMix : 1.0f);
    t.length = std::max<std::int64_t> (note.length, 1);
    if (c == nullptr)
        return t;
    if (c->misc.shiftBeats > 0.0f)
        t.start += (std::int64_t) std::llround ((double) c->misc.shiftBeats * ppq);
    if (c->misc.gateBeats > 0.0f)
    {
        const auto porta = (c->instrument == InstrumentKind::synth ? c->synth.porta : c->instrument == InstrumentKind::sampler ? c->sampler.porta : c->misc.porta) != note.porta;
        if (! (porta && c->misc.fullPorta))
            t.length = std::min (t.length, std::max<std::int64_t> (1, (std::int64_t) std::llround ((double) c->misc.gateBeats * ppq)));
    }
    return t;
}

std::int64_t maxChannelShift (const std::vector<ChannelDef>& channels) noexcept
{
    float beats = 0.0f;
    for (const auto& c : channels)
        beats = std::max (beats, c.misc.shiftBeats);
    return (std::int64_t) std::ceil ((double) beats * ppq);
}

void schedulePatternLoop (const Pattern& pattern,
                          std::int64_t patternLength,
                          double startTick,
                          int numSamples,
                          double tps,
                          EventBuffer& out,
                          float swing,
                          const std::vector<ChannelDef>* channels,
                          bool chase,
                          double linearOrigin,
                          std::uint32_t chanceSeed,
                          bool fill) noexcept
{
    if (numSamples <= 0 || patternLength <= 0 || tps <= 0.0)
        return;

    const auto linear = linearOrigin >= 0.0;
    const auto endTick = startTick + numSamples * tps;
    const auto position = linear ? startTick - linearOrigin : std::fmod (startTick, (double) patternLength);
    // once (linear): the same sample math as a loop's occurrence, for the single one at the origin
    const auto place = chance::context (chanceSeed, 0);
    const chance::Roll* roll = nullptr;
    auto emit = [&] (double t, const NoteEvent& event) {
        if (! linear)
            return emitOccurrences (t, patternLength, startTick, endTick, tps, numSamples, event, out, roll);
        const auto tick = linearOrigin + t;
        if (tick < startTick - tps || tick >= endTick)
            return;
        const auto offset = sampleInBlock (tick, tps, blockGrid (startTick, tps));
        if (offset < 0.0 || offset >= (double) numSamples)
            return;
        auto e = event;
        e.sampleOffset = (int) offset;
        if (roll != nullptr) // played once: pass 0
        {
            auto velocity = 0.0f;
            if (! chance::plays (*roll, 0, velocity))
                return;
            if (e.type == NoteEvent::Type::on)
                e.velocity = velocity;
        }
        out.add (e);
    };

    for (std::size_t noteIndex = 0; noteIndex < pattern.notes.size(); ++noteIndex)
    {
        const auto& note = pattern.notes[noteIndex];
        if ((! linear && note.start >= patternLength) || note.muted)
            continue; // outside the loop / muted note
        chance::Roll noteRoll { place, &note, &pattern.notes.vec(), noteIndex };
        noteRoll.fill = fill; // (round 190pm: a note's Condition sees the pattern's pass, emitOccurrences' count)
        roll = chance::rolls (note) ? &noteRoll : nullptr;

        NoteEvent on;
        on.type = NoteEvent::Type::on;
        on.channel = note.channel;
        on.key = note.key;
        on.velocity = note.velocity;
        on.pan = note.pan;
        on.cents = note.finePitch;
        on.porta = note.porta;
        on.modX = note.modX;
        on.modY = note.modY;
        on.release = note.release;
        on.colour = (std::int8_t) (note.colour & 15);
        const auto curved = note.curves.has(); // (issue #108: the note starts at its curves' first values)
        if (curved)
        {
            const auto v = curveValuesAt (note, 0.0);
            on.cents = v.cents, on.modX = v.modX, on.modY = v.modY;
        }
        const auto timing = noteTiming (note, swing, channelOf (channels, note.channel));
        const auto start = timing.start;

        if (note.slide)
        {
            on.type = NoteEvent::Type::slide;
            on.slideSamples = (float) ((double) std::max<std::int64_t> (note.length, 1) / tps);
            emit ((double) start, on);
            continue; // slide has no "off": the original note continues until its own end
        }
        // a note of no length (core/NoLength.h): on a generator its "off" comes at the channel's next note (round 190oz), on
        // FL's Sampler never (round 190tc); no repeats. On a Layer it is an ordinary one-step note
        if (const auto rule = note.heldStep() ? nolength::ruleFor (channelOf (channels, note.channel)) : nolength::Rule::oneStep;
            rule != nolength::Rule::oneStep)
        {
            on.lengthTicks = rule == nolength::Rule::noOff ? noOffLength : -1.0f;
            emit ((double) start, on);
            continue;
        }

        // FL's note repeat (issue #208, core/NoteRepeat.h): each strike is a note of its own, to the next strike. Round 190pm:
        // the note's ratchets too, each strike at its velocity bend (a roll of its own for the drawn velocity)
        const auto strikes = note.ratchetVelocity != 0.0f ? noterepeat::strikeCount (note, timing.length) : 1;
        const auto* const noteRollOf = roll;
        chance::Roll strikeRoll;
        noterepeat::forEachStrike (note, start, timing.length, [&] (std::int64_t strikeStart, std::int64_t strikeLength, int k) {
            const auto gain = noterepeat::strikeGain (note, k, strikes);
            roll = noteRollOf;
            if (gain != 1.0f && roll != nullptr)
            {
                strikeRoll = *roll;
                strikeRoll.gain = gain;
                roll = &strikeRoll;
            }
            on.lengthTicks = (float) strikeLength;
            auto struck = on;
            struck.velocity = noterepeat::strikeVelocity (on.velocity, gain);
            emit ((double) strikeStart, struck);
            if (chase && (double) strikeStart + tps <= position && (double) (strikeStart + strikeLength) > position)
            {
                auto chased = struck;
                chased.sampleOffset = 0; // a note crossing the start position ("Play truncated notes on transport")
                chased.lengthTicks = (float) ((double) (strikeStart + strikeLength) - position);
                auto velocity = struck.velocity;
                if (roll == nullptr || chance::plays (*roll, linear ? 0 : passAt (startTick, (double) patternLength), velocity))
                {
                    chased.velocity = velocity;
                    if (curved) // (it starts where its curves are at that point)
                    {
                        const auto v = curveValuesAt (note, position - (double) start);
                        chased.cents = v.cents, chased.modX = v.modX, chased.modY = v.modY;
                    }
                    out.add (chased);
                }
            }
            if (strikeStart + strikeLength < start + timing.length) // (the last strike's "off" is the note's own, below)
            {
                NoteEvent cut = on;
                cut.type = NoteEvent::Type::off;
                cut.velocity = 0.0f;
                emit ((double) (strikeStart + strikeLength), cut);
            }
        });
        roll = noteRollOf;
        if (curved)
        {
            // the note's repetitions sounding in this block (a loop: every pass; once: at the origin)
            auto drawn = 0.0f;
            if (linear)
            {
                if (roll == nullptr || chance::plays (*roll, 0, drawn))
                    emitCurves (note, linearOrigin + (double) start, timing.length, startTick, numSamples, tps, out);
            }
            else
            {
                const auto len = (double) patternLength;
                for (auto k = std::ceil ((startTick - (double) start - (double) timing.length) / len); (double) start + k * len < endTick; k += 1.0)
                {
                    auto velocity = 0.0f;
                    if (roll != nullptr && ! chance::plays (*roll, (std::int64_t) k, velocity))
                        continue;
                    emitCurves (note, (double) start + k * len, timing.length, startTick, numSamples, tps, out);
                }
            }
        }

        NoteEvent off = on;
        off.type = NoteEvent::Type::off;
        off.velocity = 0.0f;
        const auto length = timing.length;
        emit ((double) (start + length), off);
    }

    out.sortByOffset();
}
void ScheduledNotes::process (EventBuffer& events, int numSamples, double tps) noexcept
{
    if (numSamples <= 0 || tps <= 0.0)
        return;

    const auto total = events.size();
    auto kept = 0;
    // (round 190oz) the "off"s of held step notes whose channel starts a note in this block
    struct HeldOff { int channel, key, offset; std::uint32_t id; };
    std::array<HeldOff, 64> heldOffs; // (trivial: nothing is written unless a held step ends)
    int heldOffCount = 0;
    for (int i = 0; i < total; ++i)
    {
        const auto e = events[i];
        const auto note = e.channel >= 0 && e.key >= 0 && e.key < audioClipKeyBase;

        if (note && e.type == NoteEvent::Type::on && heldCount > 0)
            for (int k = 0; k < heldCount; ++k)
                if (held[(std::size_t) k].channel == e.channel)
                {
                    if (heldOffCount < (int) heldOffs.size())
                        heldOffs[(std::size_t) heldOffCount++] = { e.channel, held[(std::size_t) k].key, e.sampleOffset, held[(std::size_t) k].id };
                    held[(std::size_t) k] = held[(std::size_t) --heldCount];
                    break;
                }

        auto id = 0u;
        if (note && e.type == NoteEvent::Type::on && e.lengthTicks <= noOffLength)
        {
            // a note of no length on FL's Sampler (round 190tc, core/NoLength.h): its id, and no "off" ever
            id = nextId;
            nextId = nextId >= 0xffffffu ? 1u : nextId + 1u;
        }
        else if (note && e.type == NoteEvent::Type::on && e.lengthTicks < 0.0f)
        {
            // a held step note (round 190oz): its id, no end of its own; its channel's next note ends it
            id = nextId;
            nextId = nextId >= 0xffffffu ? 1u : nextId + 1u;
            if (heldCount < (int) held.size())
                held[(std::size_t) heldCount++] = { e.channel, e.key, 0.0, id };
        }
        else if (note && e.type == NoteEvent::Type::on)
        {
            if (count < capacity)
            {
                id = nextId;
                nextId = nextId >= 0xffffffu ? 1u : nextId + 1u;
                entries[(std::size_t) count++] = { e.channel, e.key,
                                                   e.lengthTicks > 0.0f ? clock + e.sampleOffset * tps + (double) e.lengthTicks
                                                                        : std::numeric_limits<double>::infinity(),
                                                   id };
            }
            else
                overflow = true;
        }
        else if (note && e.type == NoteEvent::Type::off)
        {
            // the note this "off" ends: same channel and key, ending here (a note of unknown length: any)
            const auto at = clock + e.sampleOffset * tps;
            auto match = -1;
            for (int k = 0; k < count; ++k)
            {
                const auto& entry = entries[(std::size_t) k];
                if (entry.channel == e.channel && entry.key == e.key
                    && (std::isinf (entry.end) || std::abs (entry.end - at) <= matchSamples * tps))
                {
                    match = k;
                    break;
                }
            }
            if (match >= 0)
            {
                id = entries[(std::size_t) match].id;
                entries[(std::size_t) match] = entries[(std::size_t) --count];
            }
            else if (! overflow)
                continue; // not the end of a sounding note: a note edited in behind the play head, or changed
        }
        events.at (kept) = e;
        events.at (kept++).noteId = id;
    }
    events.resize (kept);

    auto added = false;
    for (int k = 0; k < heldOffCount; ++k)
    {
        NoteEvent off;
        off.type = NoteEvent::Type::off;
        off.channel = heldOffs[(std::size_t) k].channel;
        off.key = heldOffs[(std::size_t) k].key;
        off.velocity = 0.0f;
        off.sampleOffset = heldOffs[(std::size_t) k].offset;
        off.noteId = heldOffs[(std::size_t) k].id;
        events.add (off);
        added = true;
    }
    for (int k = 0; k < count;)
    {
        const auto due = (entries[(std::size_t) k].end - clock) / tps + dueSamples; // samples into this block
        if (due >= (double) numSamples)
        {
            ++k;
            continue;
        }
        NoteEvent off;
        off.type = NoteEvent::Type::off;
        off.channel = entries[(std::size_t) k].channel;
        off.key = entries[(std::size_t) k].key;
        off.velocity = 0.0f;
        off.sampleOffset = std::clamp ((int) std::ceil (due - 1.0e-6), 0, numSamples - 1);
        off.noteId = entries[(std::size_t) k].id;
        events.add (off);
        added = true;
        entries[(std::size_t) k] = entries[(std::size_t) --count];
    }
    if (added)
        events.sortByOffset();
    clock += numSamples * tps;
}

void ScheduledNotes::moveChannels (const std::vector<int>& from) noexcept
{
    auto kept = 0;
    for (int k = 0; k < count; ++k)
    {
        auto entry = entries[(std::size_t) k];
        const auto moved = std::find (from.begin(), from.end(), entry.channel);
        if (moved == from.end())
            continue; // its channel is gone (the instrument went with it)
        entry.channel = (int) (moved - from.begin());
        entries[(std::size_t) kept++] = entry;
    }
    count = kept;
    kept = 0;
    for (int k = 0; k < heldCount; ++k) // (round 190oz: the held step notes follow their channels too)
    {
        auto entry = held[(std::size_t) k];
        const auto moved = std::find (from.begin(), from.end(), entry.channel);
        if (moved == from.end())
            continue;
        entry.channel = (int) (moved - from.begin());
        held[(std::size_t) kept++] = entry;
    }
    heldCount = kept;
}

void ScheduledNotes::forgetChannels (const char* channels, int channelCount) noexcept
{
    if (channels == nullptr)
        return;
    const auto taken = [channels, channelCount] (int c) { return c >= 0 && c < channelCount && channels[c] != 0; };
    auto kept = 0;
    for (int k = 0; k < count; ++k)
        if (! taken (entries[(std::size_t) k].channel))
            entries[(std::size_t) kept++] = entries[(std::size_t) k];
    count = kept;
    kept = 0;
    for (int k = 0; k < heldCount; ++k)
        if (! taken (held[(std::size_t) k].channel))
            held[(std::size_t) kept++] = held[(std::size_t) k];
    heldCount = kept;
}

void ScheduledNotes::adoptChannels (const ScheduledNotes& from, const char* channels, int channelCount) noexcept
{
    if (channels == nullptr || &from == this)
        return;
    const auto taken = [channels, channelCount] (int c) { return c >= 0 && c < channelCount && channels[c] != 0; };
    auto kept = 0;
    for (int k = 0; k < count; ++k)
        if (! taken (entries[(std::size_t) k].channel))
            entries[(std::size_t) kept++] = entries[(std::size_t) k];
    count = kept;
    const auto shift = clock - from.clock; // (the same at a sync point; kept exact if not)
    for (int k = 0; k < from.count; ++k)
        if (auto entry = from.entries[(std::size_t) k]; taken (entry.channel))
        {
            if (count >= capacity)
            {
                overflow = true;
                break;
            }
            entry.end += shift; // (+inf stays +inf)
            entries[(std::size_t) count++] = entry;
        }
    kept = 0;
    for (int k = 0; k < heldCount; ++k)
        if (! taken (held[(std::size_t) k].channel))
            held[(std::size_t) kept++] = held[(std::size_t) k];
    heldCount = kept;
    for (int k = 0; k < from.heldCount && heldCount < (int) held.size(); ++k)
        if (taken (from.held[(std::size_t) k].channel))
            held[(std::size_t) heldCount++] = from.held[(std::size_t) k];
    overflow = overflow || from.overflow;
    nextId = std::max (nextId, from.nextId); // (an id is never given twice: an old "off" can't end a new voice)
}

std::int64_t scheduleIndexLength (const Song& song) noexcept
{
    const auto length = song.songLength();
    return song.loopPlays() ? std::max (length, song.loopEnd) : length;
}

ScheduleIndex makeScheduleIndex (const Song& song)
{
    ScheduleIndex index;
    index.songLength = scheduleIndexLength (song); // (issue #324: a looped selection past the song's end does not wrap)
    index.maxShift = maxChannelShift (song.channels);
    index.maxNoteLength.reserve (song.patterns.size());
    index.patternLength.reserve (song.patterns.size());

    for (const auto& p : song.patterns)
    {
        std::int64_t longest = 0;
        for (const auto& n : p.notes)
            longest = std::max (longest, n.length);
        index.maxNoteLength.push_back (longest);
        index.patternLength.push_back (std::max<std::int64_t> (1, p.effectiveLength (song.meter())));
    }

    // FL's pattern clip takeover (issue #158): each pattern's clips chained by start, the list order kept on the same start
    index.nextOfPattern.assign (song.playlist.size(), -1);
    std::vector<int> order;
    order.reserve (song.playlist.size());
    for (int i = 0; i < (int) song.playlist.size(); ++i)
        if (const auto& c = song.playlist[(std::size_t) i]; c.kind == ClipKind::pattern && c.length > 0)
            order.push_back (i);
    std::stable_sort (order.begin(), order.end(), [&] (int a, int b) {
        const auto& x = song.playlist[(std::size_t) a];
        const auto& y = song.playlist[(std::size_t) b];
        return x.pattern != y.pattern ? x.pattern < y.pattern : x.start < y.start;
    });
    for (std::size_t k = 0; k + 1 < order.size(); ++k)
        if (song.playlist[(std::size_t) order[k]].pattern == song.playlist[(std::size_t) order[k + 1]].pattern)
            index.nextOfPattern[(std::size_t) order[k]] = order[k + 1];

    // round 190gp: the clips by time (one bar per bucket; wider when the song is long or the clips are many bars long, so
    // the table stays small)
    if (! song.playlist.empty())
    {
        std::int64_t last = 0, span = 0;
        for (const auto& c : song.playlist)
        {
            last = std::max (last, c.end() + 1);
            span += std::max<std::int64_t> (0, c.length);
        }
        auto bucket = std::max<std::int64_t> (1, (std::int64_t) std::max (1, song.beatsPerBar) * ppq);
        constexpr std::int64_t maxBuckets = 1 << 16, maxEntries = 1 << 21;
        while (last / bucket + 1 > maxBuckets || span / bucket + 2 * (std::int64_t) song.playlist.size() > maxEntries)
            bucket *= 2;
        const auto buckets = (std::size_t) (last / bucket + 1);
        auto of = [&] (std::int64_t tick) { return (std::size_t) std::clamp<std::int64_t> (tick < 0 ? 0 : tick / bucket, 0, (std::int64_t) buckets - 1); };
        // (round 190ys: not the automation clips — every visit of the buckets skips them: scheduleClip plays pattern and
        // audio clips, the resumes and mute follows audio clips. The automation scenario's 400 were ~85 % of the clips
        // each block visited, and a tempo automation, which splits blocks at FL's ticks, visited them again per piece)
        const auto bucketed = [] (const Clip& c) { return c.kind != ClipKind::automation; };
        index.bucketFirst.assign (buckets + 1, 0);
        for (const auto& c : song.playlist)
            if (bucketed (c))
                for (auto b = of (c.start); b <= of (c.end() + 1); ++b)
                    ++index.bucketFirst[b + 1];
        for (std::size_t b = 0; b < buckets; ++b)
            index.bucketFirst[b + 1] += index.bucketFirst[b];
        index.bucketClips.assign (index.bucketFirst.back(), 0);
        auto fill = index.bucketFirst;
        for (std::size_t i = 0; i < song.playlist.size(); ++i)
        {
            const auto& c = song.playlist[i];
            if (bucketed (c))
                for (auto b = of (c.start); b <= of (c.end() + 1); ++b)
                    index.bucketClips[fill[b]++] = (std::uint32_t) i;
        }
        index.bucketTicks = bucket;
        index.clipCount = song.playlist.size();
    }

    // round 190zh: the main swing's clips (a live controller on it is not a clip: the scheduler keeps Song::swing then)
    for (std::size_t i = 0; i < song.playlist.size(); ++i)
        if (const auto& c = song.playlist[i]; c.kind == ClipKind::automation && c.automation >= 0 && c.automation < (int) song.automations.size()
                                               && song.automations[(std::size_t) c.automation].target.kind == AutomationTargetKind::swing)
            index.swingClips.push_back ((std::uint32_t) i);

    return index;
}

float swingAt (const Song& song, const ScheduleIndex* index, double tick) noexcept
{
    if (index == nullptr || index->swingClips.empty())
        return song.swing;
    // (Song::targetValueAt's rule over the swing's clips only)
    const Clip* playing = nullptr;
    const Clip* ended = nullptr;
    for (const auto i : index->swingClips)
    {
        if (i >= song.playlist.size())
            continue;
        const auto& c = song.playlist[i];
        if (c.kind != ClipKind::automation || c.automation < 0 || c.automation >= (int) song.automations.size() || c.length <= 0 || c.muted
            || song.isTrackMuted (c.track) || song.automations[(std::size_t) c.automation].target.kind != AutomationTargetKind::swing
            || tick < (double) c.start)
            continue;
        if (tick < (double) c.end())
        {
            if (playing == nullptr || c.start > playing->start || (c.start == playing->start && c.automation < playing->automation))
                playing = &c;
        }
        else if (ended == nullptr || c.end() > ended->end() || (c.end() == ended->end() && c.start > ended->start))
            ended = &c;
    }
    float v = std::numeric_limits<float>::quiet_NaN();
    if (playing != nullptr)
        v = song.automations[(std::size_t) playing->automation].playAt (tick - (double) playing->start + (double) playing->offset, tick);
    else if (ended != nullptr)
        v = song.automations[(std::size_t) ended->automation].playAt ((double) (ended->length + ended->offset), (double) ended->end());
    return std::isnan (v) ? song.swing : fltarget::swingAmount (v);
}

namespace
{
// Does Playlist clip `clip` play in Song mode (scheduleSong's own test)? zoneEnd = Song::performanceZoneEnd().
bool clipPlaysInSong (const Song& song, const Clip& clip, std::int64_t zoneEnd) noexcept
{
    if (song.auditionLane >= 0) // comping (round 177c): an auditioned take lane plays instead of its comp track
    {
        if (clip.track == song.auditionComp)
            return false;
        if (clip.track != song.auditionLane && (clip.muted || song.isTrackMuted (clip.track)))
            return false;
    }
    else if (clip.muted || song.isTrackMuted (clip.track))
        return false;
    return clip.start >= zoneEnd; // Performance mode: the zone's clips play only when launched
}

std::int64_t stopsAtFor (const Song& song, std::size_t clipIndex, const ScheduleIndex* index, std::int64_t zoneEnd) noexcept
{
    constexpr auto never = std::numeric_limits<std::int64_t>::max();
    if (! song.patternClipTakeover || clipIndex >= song.playlist.size())
        return never;
    const auto& clip = song.playlist[clipIndex];
    if (clip.kind != ClipKind::pattern)
        return never;
    if (index != nullptr && index->nextOfPattern.size() == song.playlist.size())
    {
        for (auto i = index->nextOfPattern[clipIndex]; i >= 0; i = index->nextOfPattern[(std::size_t) i])
            if (clipPlaysInSong (song, song.playlist[(std::size_t) i], zoneEnd))
                return song.playlist[(std::size_t) i].start;
        return never;
    }
    auto stops = never;
    for (std::size_t i = 0; i < song.playlist.size(); ++i)
    {
        const auto& d = song.playlist[i];
        if (i == clipIndex || d.kind != ClipKind::pattern || d.pattern != clip.pattern || d.length <= 0)
            continue;
        if (d.start < clip.start || (d.start == clip.start && i < clipIndex) || d.start >= stops)
            continue;
        if (clipPlaysInSong (song, d, zoneEnd))
            stops = d.start;
    }
    return stops;
}
} // namespace

std::int64_t patternClipStopsAt (const Song& song, std::size_t clipIndex, const ScheduleIndex* index) noexcept
{
    return stopsAtFor (song, clipIndex, index, song.performanceZoneEnd());
}

PlaybackLoop playbackLoop (bool songMode, double loopStart, double loopEnd, double songLength, double songStart) noexcept
{
    if (! songMode)
        return {};
    if (loopEnd > loopStart)
        return { loopStart, loopEnd };
    if (songStart > 0.0 && songStart < songLength)
        return { songStart, songLength };
    return { 0.0, std::max (0.0, songLength) };
}

double hostPositionTick (const Song& song, double tick, std::int64_t songLength, HostRun run) noexcept
{
    tick = std::max (0.0, tick);
    if (song.mode == PlayMode::song)
        return song.hasLoop() || (run.live && run.runsOn) ? tick : std::fmod (tick, (double) std::max<std::int64_t> (1, songLength));
    if (song.patterns.empty())
        return tick;
    return std::fmod (tick, (double) patternrange::period (song, run.range));
}

HostPositionWrap hostPositionWrap (const Song& song, std::int64_t songLength, HostRun run) noexcept
{
    if (song.mode == PlayMode::song && run.live) // (round 190us: as live playback's transport wraps)
    {
        if (song.loopPlays() && ! run.noLoopRegion)
            return { (double) song.loopEnd, (double) song.loopStart };
        return run.runsOn ? HostPositionWrap {} : HostPositionWrap { (double) std::max<std::int64_t> (1, songLength), 0.0 };
    }
    if (song.mode == PlayMode::song)
    {
        if (song.loopPlays())
            return { (double) song.loopEnd, (double) song.loopStart };
        return song.hasLoop() ? HostPositionWrap {} : HostPositionWrap { (double) std::max<std::int64_t> (1, songLength), 0.0 };
    }
    if (song.patterns.empty())
        return {};
    if (run.range.active()) // (round 192e: the Piano roll's time selection plays)
        return { (double) run.range.to, (double) run.range.from };
    return { (double) patternrange::period (song, {}), 0.0 };
}

bool hostLooping (const Song& song, HostRun run) noexcept
{
    if (song.mode == PlayMode::song && run.live)
        return song.loopPlays() && ! run.noLoopRegion && ! run.runsOn;
    if (song.mode == PlayMode::pattern && run.range.active())
        return true;
    return song.hasLoop();
}

// An audio clip's note (round 190ey: out of scheduleClip, so a Playlist preview plays the clip through its channel the
// same way, AudioEngine::previewClipThroughChannel): the "on" at the clip's start.
NoteEvent audioClipNote (const Song& song, const Clip& clip, std::size_t clipIndex, double tps) noexcept
{
    const auto secondsPerTick = 60.0 / (std::max (song.bpm, 1.0) * ppq);
    NoteEvent e;
    e.channel = clip.channel;
    e.key = audioClipKey (clipIndex);
    e.velocity = clip.gain;
    e.pan = clip.pan;
    e.fadeIn = (float) ((double) clip.effectiveFadeIn() / tps);
    e.fadeOut = (float) ((double) clip.effectiveFadeOut() / tps);
    e.fadeShape = (std::uint16_t) ((clip.crossfadeIn > 0 || (clip.fadeIn > 0 && (clip.linearFades & 1) == 0) ? 1 : 0)
                                   | (clip.crossfadeOut > 0 || (clip.fadeOut > 0 && (clip.linearFades & 2) == 0) ? 2 : 0)
                                   | (clip.reversed ? 4 : 0)
                                   // a comp crossfade (round 177c): the equal-power curve, which wins over bits 0 / 1
                                   | ((clip.fadeCurve & 1) != 0 ? 8 : 0) | ((clip.fadeCurve & 2) != 0 ? 16 : 0));
    // an automatic crossfade, or a comp crossfade, has no tension of its own here
    e.fadeInTension = clip.crossfadeIn > 0 || (clip.fadeCurve & 1) != 0 ? 0.0f : clip.fadeInTension;
    e.fadeOutTension = clip.crossfadeOut > 0 || (clip.fadeCurve & 2) != 0 ? 0.0f : clip.fadeOutTension;
    e.clipPitch = clip.pitch; // FL 2026's clip pitch (round 167k): shifted, the clip's length stays
    e.clipStretch = (float) clip.stretch; // FL 2026's clip stretch (round 167l)
    // the clip's own envelopes (round 190gi): only an active one reaches the voice (a flat or missing one costs nothing)
    e.clipEnvelope = clipenv::activeOf (song, clip) != nullptr ? clip.envelope : -1;
    e.clipEnvTick = (double) clip.offset + (double) clip.offsetFraction;

    // FL's per-clip edge declicker (round 189i, clipops::declickChoice): a Disabled side plays without the channel's
    // declicker, a manual side neither. FL /R renders (round 189l): a side FL marks as joined seamlessly (choice 1)
    // still takes it, so two clips that continue each other crossfade through the release and the attack; round 190sr
    // (issue #349, FL 2026's own Slice tool and /R render): a START marked joined takes no attack (the cut plays as the
    // uncut clip)
    const auto declickBits = [&]
    {
        std::uint16_t bits = 0;
        for (int side = 0; side < 2; ++side)
        {
            // (issue #349, round 190sr: FL 2026 plays a start "joined seamlessly" (a cut's right piece) without the attack:
            // its render of a cut clip equals the uncut one; clipops::updateJoins keeps the mark only while the pieces join)
            const auto off = clipops::declickChoice (clip, side) == clipops::declickDisabled
                             || (side == 0 && clipops::declickChoice (clip, side) == clipops::declickJoined);
            bits |= (std::uint16_t) ((off ? (side == 0 ? 32 : 64) : 0) | (clipops::manualFade (clip, side) ? (side == 0 ? 128 : 256) : 0));
        }
        // (round 190yk: a START marked joined seamlessly also sets bit 10 — engine revision 16 holds a sharp end's last
        // frame under FL's end fade, but not the left piece's that this start continues: FL's render of its own cut
        // equals the uncut clip)
        if (clipops::declickChoice (clip, 0) == clipops::declickJoined)
            bits |= 1024;
        return bits;
    };
    e.fadeShape |= declickBits();
    e.type = NoteEvent::Type::on;
    e.startSeconds = std::max (0.0, ((double) clip.offset + (double) clip.offsetFraction) * secondsPerTick);
    e.clipElapsed = 0.0f;
    e.clipRemaining = (float) ((double) clip.length / std::max (1.0e-12, tps));
    return e;
}

namespace
{
// Round 190gp: calls `visit (clipIndex)` in Playlist order for every clip that can play in the block [loopStart,
// loopEnd) of the song loop of length `loop` (and, when the block crosses the loop's end, in [0, loopEnd − loop)): the
// clips of the index's buckets that cover those ticks, each once. Without an index for this Playlist, or for a block
// that spans many buckets, every clip (the old walk). scheduleClip itself decides what a visited clip plays, so the
// events, and their order, are the same either way.
template <typename Visit>
void forClipsInBlock (const Song& song, const ScheduleIndex* index, std::int64_t loop, double loopStart, double loopEnd, Visit&& visit) noexcept
{
    constexpr int maxRanges = 8;
    std::array<std::uint32_t, maxRanges> at {}, stop {};
    int ranges = 0;
    auto add = [&] (double from, double to) {
        const auto bucket = (double) index->bucketTicks;
        const auto buckets = (std::int64_t) index->bucketFirst.size() - 1;
        const auto b0 = std::max<std::int64_t> (0, (std::int64_t) std::floor (from / bucket));
        const auto b1 = std::min<std::int64_t> (buckets - 1, (std::int64_t) std::floor (to / bucket));
        for (auto b = b0; b <= b1; ++b)
        {
            if (ranges == maxRanges)
                return false;
            at[(std::size_t) ranges] = index->bucketFirst[(std::size_t) b];
            stop[(std::size_t) ranges] = index->bucketFirst[(std::size_t) b + 1];
            ++ranges;
        }
        return true;
    };
    const auto usable = index != nullptr && index->bucketTicks > 0 && index->clipCount == song.playlist.size()
                        && std::isfinite (loopStart) && std::isfinite (loopEnd) && add (loopStart, loopEnd)
                        && (loopEnd <= (double) loop || add (0.0, loopEnd - (double) loop));
    if (! usable)
    {
        for (std::size_t clipIndex = 0; clipIndex < song.playlist.size(); ++clipIndex)
            visit (clipIndex);
        return;
    }
    // the buckets' lists merged in Playlist order (a clip in several of them, once)
    auto previous = std::numeric_limits<std::uint32_t>::max();
    for (;;)
    {
        auto best = std::numeric_limits<std::uint32_t>::max();
        for (int r = 0; r < ranges; ++r)
            if (at[(std::size_t) r] < stop[(std::size_t) r])
                best = std::min (best, index->bucketClips[at[(std::size_t) r]]);
        if (best == std::numeric_limits<std::uint32_t>::max())
            return;
        for (int r = 0; r < ranges; ++r)
            if (at[(std::size_t) r] < stop[(std::size_t) r] && index->bucketClips[at[(std::size_t) r]] == best)
                ++at[(std::size_t) r];
        if (best != previous)
            visit ((std::size_t) best);
        previous = best;
    }
}

// Round 190pm (P19): what a pattern clip's notes with a Condition see — the passes of a launched clip before this one
// (Clip-launch / Performance loops, 0 in the Playlist) and Fill
struct NotePasses
{
    std::int64_t launch = 0;
    bool fill = false;
};

// One clip of the Playlist (or a performance-mode launch, played as a clip of its own), its events in the block.
// [loopStart, loopEnd) = the block within the song loop of length `loop`.
void scheduleClip (const Song& song, const Clip& clip, std::size_t clipIndex, double startTick, double endTick, int numSamples,
                   double tps, std::int64_t loop, double loopStart, double loopEnd, bool resume, const ScheduleIndex* index,
                   EventBuffer& out, bool chase = false, const std::int64_t* takeoverZoneEnd = nullptr, NotePasses passes = {}) noexcept
{
    // takeoverZoneEnd: FL's pattern clip takeover applies (stopsAtFor with that zone end), else never. Round 190ge: worked
    // out only for a pattern clip the block reaches (it was found for every clip of the Playlist at every block: the
    // walk along the pattern's later clips was the scheduler's largest cost in big projects)
    auto overlaps = [&] (double from, double to) {
        return (from < loopEnd && to > loopStart) || (loopEnd > (double) loop && from < loopEnd - (double) loop);
    };
    const auto secondsPerTick = 60.0 / (std::max (song.bpm, 1.0) * ppq);

    if (clip.kind == ClipKind::audio)
    {
        if (clip.channel < 0 || clip.channel >= (int) song.channels.size() || clip.length <= 0)
            return;

        // (round 190ge: a clip the block does not reach is left before its note is made — it was made for every audio
        // clip of the Playlist at every block)
        const auto resumes = resume && loopStart > (double) clip.start && loopStart < (double) clip.end();
        const auto reached = overlaps ((double) clip.start, (double) clip.end() + 1.0);
        if (! resumes && ! reached)
            return;

        auto e = audioClipNote (song, clip, clipIndex, tps);

        if (resumes)
        {
            e.type = NoteEvent::Type::on;
            e.sampleOffset = 0;
            e.startSeconds = ((double) clip.offset + (double) clip.offsetFraction + loopStart - (double) clip.start) * secondsPerTick;
            e.clipElapsed = (float) ((loopStart - (double) clip.start) / tps);
            e.clipRemaining = (float) (((double) clip.end() - loopStart) / tps);
            e.clipEnvTick = clipenv::clipTick (clip, loopStart);
            out.add (e);
        }

        if (! reached)
            return;

        e.type = NoteEvent::Type::on;
        e.startSeconds = std::max (0.0, ((double) clip.offset + (double) clip.offsetFraction) * secondsPerTick);
        e.clipElapsed = 0.0f;
        e.clipRemaining = (float) ((double) clip.length / tps);
        e.clipEnvTick = (double) clip.offset + (double) clip.offsetFraction;
        emitOccurrences ((double) clip.start, loop, startTick, endTick, tps, numSamples, e, out);

        e.type = NoteEvent::Type::off;
        e.startSeconds = 0.0;
        emitOccurrences ((double) clip.end(), loop, startTick, endTick, tps, numSamples, e, out);
        return;
    }

    if (clip.kind != ClipKind::pattern || clip.pattern < 0 || clip.pattern >= (int) song.patterns.size() || clip.length <= 0)
        return;

    // one tick of slack to catch the "off" that falls exactly at the end of the clip
    if (! overlaps ((double) clip.start, (double) clip.end() + 1.0))
        return;

    const auto stopsAt = takeoverZoneEnd != nullptr ? stopsAtFor (song, clipIndex, index, *takeoverZoneEnd) : std::numeric_limits<std::int64_t>::max();
    const auto& pattern = song.patterns[(std::size_t) clip.pattern];
    const auto& notes = pattern.notes.vec();
    // LYNX extra (stretchedClipsLoop(), default on; issue #25): a pattern clip longer than its pattern loops it (FL
    // plays it once, round 168k; the Playlist draws what plays): pass k plays the pattern's notes k·L later, L = the
    // pattern's length. A clip within its pattern, or the option off, is one pass of the notes in [offset, offset + length).
    const auto period = index != nullptr && (std::size_t) clip.pattern < index->patternLength.size()
                            ? index->patternLength[(std::size_t) clip.pattern]
                            : std::max<std::int64_t> (1, pattern.effectiveLength (song.meter()));
    const auto repeats = stretchedClipsLoop() && clip.offset + clip.length > period;
    const auto firstPass = repeats ? clip.offset / period : 0, lastPass = repeats ? (clip.offset + clip.length - 1) / period : 0;
    // a clip may play through a groove of the pool (round 190bv, core/Groove.h; Playlist clips too since round 190fm):
    // its notes sound moved and accented, the pattern stays as written. No groove (every clip saved before, every project
    // without a pool): nothing here. (ofClip only reads: no allocation on the audio thread)
    const auto* clipGroove = groove::ofClip (song, clip);
    const auto grooveReach = clipGroove != nullptr ? (double) groove::maxShift (*clipGroove, song.grooves.amount) : 0.0;

    // one pass: the notes `shift` ticks later (pass ticks = pattern ticks + shift)
    auto playPass = [&] (std::int64_t shift) {
        auto first = notes.begin(), last = notes.end();

        // with the index and without the block wrapping around the end of the song: only the notes whose "on" or "off"
        // can fall in the block (swing delays by at most half a step)
        if (index != nullptr && loopEnd <= (double) loop && (std::size_t) clip.pattern < index->maxNoteLength.size())
        {
            const auto local = (double) (clip.offset - clip.start - shift);
            const auto from = loopStart + local - (double) (ticksPerStep + index->maxNoteLength[(std::size_t) clip.pattern] + index->maxShift) - 1.0 - grooveReach;
            const auto to = loopEnd + local + 1.0 + grooveReach;
            if (to < 0.0 || (repeats && from >= (double) period))
                return;
            first = std::lower_bound (notes.begin(), notes.end(), from, [] (const Note& n, double t) { return (double) n.start < t; });
            last = std::upper_bound (first, notes.end(), to, [] (double t, const Note& n) { return t < (double) n.start; });
        }

        // the draws of this clip's pass (round 187c): its own, apart from the other clips of the pattern
        const auto place = chance::context (song.chanceSeed, ((std::uint64_t) clip.track << 44) ^ (std::uint64_t) clip.start, shift);
        // round 190pm: a Condition counts the clip's passes as heard — the passes of a launched clip's loops before this
        // one, this pass of its repeats, and (emitOccurrences' count) each song loop going round again
        const auto passCount = lastPass - firstPass + 1;
        const auto clipPass = (repeats ? shift / period - firstPass : 0) + passes.launch * passCount;
        for (auto it = first; it != last; ++it)
        {
            const auto& note = *it;
            if (repeats && note.start >= period) // a pass is the pattern's length
                continue;
            chance::Roll noteRoll { place, &note, &notes, (std::size_t) (it - notes.begin()) };
            noteRoll.passBase = clipPass;
            noteRoll.passStride = passCount;
            noteRoll.fill = passes.fill;
            const auto* roll = chance::rolls (note) ? &noteRoll : nullptr;
            const auto start = note.start + shift; // where the note is in the clip's passes

            if (note.muted || start >= clip.offset + clip.length)
                continue;

            // round 190zh: a clip on the main swing sets it at the note's place in the song (swingAt; Song::swing without one)
            const auto swing = index != nullptr && ! index->swingClips.empty()
                                   ? swingAt (song, index, (double) (clip.start + (start - clip.offset)))
                                   : song.swing;
            const auto timing = noteTiming (note, scheduledSwing (swing, song.swingEighths), channelOf (&song.channels.vec(), note.channel));
            auto grooveShift = (std::int64_t) 0;
            auto grooveVelocity = note.velocity;
            if (clipGroove != nullptr)
            {
                const auto played = groove::apply (*clipGroove, song.grooves.amount, note.start, note.velocity,
                                                   groove::randomBits (song.chanceSeed, (std::size_t) (it - notes.begin()),
                                                                       clip.start - clip.offset + shift));
                grooveShift = played.start - note.start;
                grooveVelocity = played.velocity;
            }
            auto on = std::clamp (clip.start + (start - clip.offset) + (timing.start - note.start) + grooveShift, clip.start, clip.end() - 1);
            auto off = std::min (on + timing.length, clip.end());
            // round 191k-A (ChannelDef::engineRev 32, Song::flRenderStop): FL's render stops one FL tick before the end
            // of an FL project's song: a note held there is released there
            if (song.flRenderStop > 0 && on < song.flRenderStop && off > song.flRenderStop)
                if (const auto* ch = channelOf (&song.channels.vec(), note.channel); ch != nullptr && ch->engineRev >= 32)
                    off = song.flRenderStop;

            // FL's "Play truncated notes in clips" (FUN_010608a0): a note starting before the clip's offset keeps what is
            // left of it from the clip's start (dropped when nothing is left); off: dropped. A held step note has
            // nothing left (length 0 in FL, round 190oz)
            const auto noLengthRule = note.heldStep() ? nolength::ruleFor (channelOf (&song.channels.vec(), note.channel)) : nolength::Rule::oneStep;
            if (start < clip.offset && noLengthRule != nolength::Rule::oneStep)
                continue;
            if (start < clip.offset)
            {
                const auto left = start + timing.length - clip.offset;
                if (! song.playTruncatedNotes || left < 1)
                    continue;
                on = clip.start;
                off = std::min (clip.start + left, clip.end());
            }

            // FL's pattern clip takeover (issue #158): from where a later clip of this pattern starts, this clip starts
            // no more notes (the ones already playing go on to their ends)
            if (on >= stopsAt)
                continue;

            NoteEvent e;
            e.type = NoteEvent::Type::on;
            e.channel = note.channel;
            // round 190pf (core/ChordLane.h): a channel that follows the Chord lane plays the note moved onto the chord
            // under it (its "off" comes from this event, so it has the same key); every other channel: the note's key
            e.key = chordlane::playedKey (song, channelOf (&song.channels.vec(), note.channel), note.key, on);
            e.velocity = grooveVelocity;
            e.pan = note.pan;
            e.cents = note.finePitch;
            e.porta = note.porta;
            e.modX = note.modX;
            e.modY = note.modY;
            e.release = note.release;
            e.colour = (std::int8_t) (note.colour & 15);
            // round 190om: a note's own curves (issue #108, core/NoteCurves.h; an imported module's pitch slides) play in
            // the Playlist's clips too — the note starts where its curves are (where the clip cuts in, for a truncated one)
            // and their moves go to its voices; before, only pattern mode played them. Notes without curves: unchanged.
            const auto curvedAt = note.curves.has() ? (double) on - (start < clip.offset ? (double) (clip.offset - start) : 0.0) : -1.0;
            if (curvedAt >= 0.0)
            {
                const auto v = curveValuesAt (note, (double) on - curvedAt);
                e.cents = v.cents, e.modX = v.modX, e.modY = v.modY;
            }

            if (note.slide)
            {
                e.type = NoteEvent::Type::slide;
                e.slideSamples = (float) ((double) (off - on) / tps);
                emitOccurrences ((double) on, loop, startTick, endTick, tps, numSamples, e, out, roll);
                continue;
            }
            if (noLengthRule != nolength::Rule::oneStep) // a note of no length (core/NoLength.h): no repeats, no "off" of its own
            {
                e.lengthTicks = noLengthRule == nolength::Rule::noOff ? noOffLength : -1.0f;
                emitOccurrences ((double) on, loop, startTick, endTick, tps, numSamples, e, out, roll);
                continue;
            }

            // FL's note repeat (issue #208, core/NoteRepeat.h): each strike a note of its own, to the next strike. Round 190pm:
            // the ratchets too (split over the note's whole length: the end of the clip cuts them), at their velocity bend
            const auto strikes = note.ratchetVelocity != 0.0f ? noterepeat::strikeCount (note, timing.length) : 1;
            const auto* const noteRollOf = roll;
            chance::Roll strikeRoll;
            noterepeat::forEachStrike (note, on, off - on, [&] (std::int64_t strikeOn, std::int64_t strikeLength, int k) {
                const auto gain = noterepeat::strikeGain (note, k, strikes);
                const auto* roll = noteRollOf;
                if (gain != 1.0f && roll != nullptr)
                {
                    strikeRoll = *roll;
                    strikeRoll.gain = gain;
                    roll = &strikeRoll;
                }
                const auto strikeOff = strikeOn + strikeLength;
                auto s = e;
                s.lengthTicks = (float) strikeLength;
                s.velocity = noterepeat::strikeVelocity (e.velocity, gain);
                emitOccurrences ((double) strikeOn, loop, startTick, endTick, tps, numSamples, s, out, roll);
                if (chase && (double) strikeOn + tps <= loopStart && (double) strikeOff > loopStart)
                {
                    s.sampleOffset = 0; // a note crossing the start position ("Play truncated notes on transport")
                    s.lengthTicks = (float) ((double) strikeOff - loopStart);
                    auto velocity = s.velocity;
                    if (roll == nullptr || chance::plays (*roll, passAt (startTick, (double) loop), velocity))
                    {
                        auto chased = s;
                        chased.velocity = velocity;
                        out.add (chased);
                    }
                }
                s.type = NoteEvent::Type::off;
                s.velocity = 0.0f;
                emitOccurrences ((double) strikeOff, loop, startTick, endTick, tps, numSamples, s, out, roll);
            }, 4096, start < clip.offset ? -1 : timing.length);
            if (curvedAt >= 0.0) // (each repetition of the song's loop that reaches this block)
            {
                const auto length = std::max<std::int64_t> (1, off - (std::int64_t) curvedAt);
                const auto len = (double) loop;
                for (auto k = len > 0.0 ? std::ceil ((startTick - curvedAt - (double) length) / len) : 0.0; curvedAt + k * len < endTick; k += 1.0)
                {
                    if (curvedAt + k * len + (double) length > startTick)
                        emitCurves (note, curvedAt + k * len, length, startTick, numSamples, tps, out);
                    if (len <= 0.0)
                        break;
                }
            }
        }
    };

    if (! repeats)
        return playPass (0);
    auto from = firstPass, to = lastPass;
    if (index != nullptr && loopEnd <= (double) loop && (std::size_t) clip.pattern < index->maxNoteLength.size())
    {
        // only the passes the block can reach (a long clip of a short pattern has many)
        const auto slack = (double) (ticksPerStep + index->maxNoteLength[(std::size_t) clip.pattern] + index->maxShift) + 1.0;
        const auto at = [&] (double tick) { return (std::int64_t) std::floor ((tick - (double) clip.start + (double) clip.offset) / (double) period); };
        from = std::max (from, at (loopStart - slack));
        to = std::min (to, at (loopEnd + 1.0));
    }
    for (auto pass = from; pass <= to; ++pass)
        playPass (pass * period);
}
} // namespace

void scheduleSingleClip (const Song& song, const Clip& clip, std::size_t clipIndex, double startTick, int numSamples, double tps,
                         EventBuffer& out, const ScheduleIndex* index, std::int64_t pass, bool fill) noexcept
{
    if (numSamples <= 0 || tps <= 0.0)
        return;
    const auto endTick = startTick + numSamples * tps;
    // a "loop" longer than anything played: the clip plays once, where it is
    const auto loop = (std::max<std::int64_t> ((std::int64_t) std::ceil (endTick), clip.end()) + 1) * 2;
    scheduleClip (song, clip, clipIndex, startTick, endTick, numSamples, tps, loop, startTick, endTick, false, index, out, false, nullptr,
                  NotePasses { pass, fill });
}

void scheduleSong (const Song& song, double startTick, int numSamples, double tps, EventBuffer& out, bool resume,
                   const ScheduleIndex* index, bool wrap, bool chase, bool fill) noexcept
{
    if (numSamples <= 0 || tps <= 0.0 || song.playlist.empty())
        return;

    const auto endTick = startTick + numSamples * tps;
    auto loop = index != nullptr ? index->songLength : scheduleIndexLength (song);
    if (! wrap) // a "loop" longer than anything played: nothing starts over
        loop = std::max<std::int64_t> (loop, (std::int64_t) std::ceil (endTick) + 1) * 2;

    // Block window within the loop; if it crosses the end, it becomes two windows.
    const auto loopStart = std::fmod (startTick, (double) loop);
    const auto loopEnd = loopStart + (endTick - startTick);

    const auto zoneEnd = song.performanceZoneEnd();

    forClipsInBlock (song, index, loop, loopStart, loopEnd, [&] (std::size_t clipIndex) {
        const auto& clip = song.playlist[clipIndex];

        // muted clips and tracks, comping auditions; Performance mode: the zone's clips play only when launched
        // (schedulePerformance)
        if (! clipPlaysInSong (song, clip, zoneEnd))
            return;

        scheduleClip (song, clip, clipIndex, startTick, endTick, numSamples, tps, loop, loopStart, loopEnd, resume, index, out, chase, &zoneEnd,
                      NotePasses { 0, fill });
    });

    out.sortByOffset();
}
bool resumeAudioClipAt (const Song& song, const Clip& clip, std::size_t key, double at, double tps, EventBuffer& out) noexcept
{
    if (clip.kind != ClipKind::audio || clip.channel < 0 || clip.channel >= (int) song.channels.size() || clip.length <= 0 || tps <= 0.0
        || ! (at > (double) clip.start && at < (double) clip.end()))
        return false;
    // (as scheduleClip's resume)
    const auto secondsPerTick = 60.0 / (std::max (song.bpm, 1.0) * ppq);
    auto e = audioClipNote (song, clip, key, tps);
    e.type = NoteEvent::Type::on;
    e.sampleOffset = 0;
    e.startSeconds = ((double) clip.offset + (double) clip.offsetFraction + at - (double) clip.start) * secondsPerTick;
    e.clipElapsed = (float) ((at - (double) clip.start) / tps);
    e.clipRemaining = (float) (((double) clip.end() - at) / tps);
    e.clipEnvTick = clipenv::clipTick (clip, at);
    out.add (e);
    return true;
}

void scheduleResumedAudio (const Song& song, const std::vector<std::uint8_t>& channels, double startTick, int numSamples, double tps,
                           EventBuffer& out, const ScheduleIndex* index, bool wrap, const TrackMask* skipTracks) noexcept
{
    if (numSamples <= 0 || tps <= 0.0 || song.playlist.empty() || channels.empty())
        return;
    const auto endTick = startTick + numSamples * tps;
    auto loop = index != nullptr ? index->songLength : scheduleIndexLength (song);
    if (! wrap)
        loop = std::max<std::int64_t> (loop, (std::int64_t) std::ceil (endTick) + 1) * 2;
    const auto loopStart = std::fmod (startTick, (double) loop);
    const auto loopEnd = loopStart + (endTick - startTick);
    const auto zoneEnd = song.performanceZoneEnd();
    auto any = false;
    forClipsInBlock (song, index, loop, loopStart, loopEnd, [&] (std::size_t clipIndex) {
        const auto& clip = song.playlist[clipIndex];
        if (clip.kind != ClipKind::audio || clip.channel < 0 || (std::size_t) clip.channel >= channels.size() || channels[(std::size_t) clip.channel] == 0
            || ! clipPlaysInSong (song, clip, zoneEnd))
            return;
        if (skipTracks != nullptr && clip.track >= 0 && clip.track < scheduleMaskTracks && (*skipTracks)[(std::size_t) clip.track])
            return;
        any = resumeAudioClipAt (song, clip, clipIndex, loopStart, tps, out) || any;
    });
    if (any)
        out.sortByOffset();
}

int followPlaylistMutes (const Song& song, double startTick, double tps, EventBuffer& out, const ScheduleIndex* index, bool wrap,
                         int (*sounding) (void*, int, int), void* context, const TrackMask* skipTracks) noexcept
{
    if (tps <= 0.0 || song.playlist.empty() || sounding == nullptr)
        return 0;
    auto loop = index != nullptr ? index->songLength : scheduleIndexLength (song);
    if (! wrap)
        loop = std::max<std::int64_t> (loop, (std::int64_t) std::ceil (startTick + tps) + 1) * 2;
    if (loop <= 0)
        return 0;
    const auto at = std::fmod (startTick, (double) loop);
    const auto zoneEnd = song.performanceZoneEnd();
    int added = 0;
    // (the clips under the block's first sample: a window of one sample)
    forClipsInBlock (song, index, loop, at, at + tps, [&] (std::size_t clipIndex) {
        const auto& clip = song.playlist[clipIndex];
        if (clip.kind != ClipKind::audio || clip.channel < 0 || clip.channel >= (int) song.channels.size() || clip.length <= 0
            || ! (at > (double) clip.start && at < (double) clip.end()))
            return;
        if (skipTracks != nullptr && clip.track >= 0 && clip.track < scheduleMaskTracks && (*skipTracks)[(std::size_t) clip.track])
            return;
        const auto key = audioClipKey (clipIndex);
        const auto state = sounding (context, clip.channel, key);
        if (state < 0)
            return;
        if (! clipPlaysInSong (song, clip, zoneEnd))
        {
            if (state > 0) // muted under the song position: its voice ends now (with its channel's declick)
            {
                auto off = audioClipNote (song, clip, clipIndex, tps);
                off.type = NoteEvent::Type::off;
                off.sampleOffset = 0;
                off.startSeconds = 0.0;
                out.add (off);
                ++added;
            }
        }
        else if (state == 0 && resumeAudioClipAt (song, clip, clipIndex, at, tps, out)) // un-muted: it goes on from here
            ++added;
    });
    return added;
}

std::uint64_t playlistMuteSignature (const Song& song) noexcept
{
    std::uint64_t h = 1469598103934665603ull;
    const auto mix = [&h] (std::uint64_t v) {
        h ^= v;
        h *= 1099511628211ull;
    };
    mix ((std::uint64_t) song.playlistTracks.size());
    for (std::size_t t = 0; t < song.playlistTracks.size(); ++t)
        if (song.playlistTracks[t].muted)
            mix (t + 1);
    mix ((std::uint64_t) (song.auditionLane + 2));
    mix ((std::uint64_t) (song.auditionComp + 2));
    mix ((std::uint64_t) song.playlist.size());
    for (std::size_t c = 0; c < song.playlist.size(); ++c)
        if (song.playlist[c].muted)
            mix (c + 0x100000000ull);
    return h;
}

void scheduleSongAround (const Song& song, const TrackMask& taken, const TrackMask& givenBack, double startTick, int numSamples,
                         double tps, EventBuffer& out, bool resume, const ScheduleIndex* index, bool wrap, bool chase, bool fill) noexcept
{
    if (taken.none() && givenBack.none())
        return scheduleSong (song, startTick, numSamples, tps, out, resume, index, wrap, chase, fill);
    if (numSamples <= 0 || tps <= 0.0 || song.playlist.empty())
        return;

    const auto endTick = startTick + numSamples * tps;
    auto loop = index != nullptr ? index->songLength : scheduleIndexLength (song);
    if (! wrap)
        loop = std::max<std::int64_t> (loop, (std::int64_t) std::ceil (endTick) + 1) * 2;
    const auto loopStart = std::fmod (startTick, (double) loop);
    const auto loopEnd = loopStart + (endTick - startTick);
    const auto zoneEnd = song.performanceZoneEnd();

    forClipsInBlock (song, index, loop, loopStart, loopEnd, [&] (std::size_t clipIndex) {
        const auto& clip = song.playlist[clipIndex];
        if (clip.muted || song.isTrackMuted (clip.track) || clip.start < zoneEnd)
            return;
        const auto inMask = clip.track >= 0 && clip.track < scheduleMaskTracks;
        if (inMask && taken[(std::size_t) clip.track])
        {
            // only the ends: what the track was sounding still stops
            const auto first = out.size();
            scheduleClip (song, clip, clipIndex, startTick, endTick, numSamples, tps, loop, loopStart, loopEnd, false, index, out, false, &zoneEnd,
                          NotePasses { 0, fill });
            auto kept = first;
            for (int i = first; i < out.size(); ++i)
                if (out[i].type == NoteEvent::Type::off)
                    out.at (kept++) = out[i];
            out.resize (kept);
            return;
        }
        const auto back = inMask && givenBack[(std::size_t) clip.track];
        scheduleClip (song, clip, clipIndex, startTick, endTick, numSamples, tps, loop, loopStart, loopEnd, resume || back, index, out, chase || back,
                      &zoneEnd, NotePasses { 0, fill });
    });
    out.sortByOffset();
}

int followClipsAt (const Song& song, double startTick, double tps, EventBuffer& out, std::int64_t songLength, bool wrap,
                   int (*sounding) (void*, int, int), void* context, const ClipVoice* voices, int voiceCount) noexcept
{
    if (tps <= 0.0 || song.playlist.empty() || sounding == nullptr)
        return 0;
    auto loop = songLength;
    if (! wrap)
        loop = std::max<std::int64_t> (loop, (std::int64_t) std::ceil (startTick + tps) + 1) * 2;
    if (loop <= 0)
        return 0;
    const auto at = std::fmod (startTick, (double) loop);
    const auto zoneEnd = song.performanceZoneEnd();
    int added = 0;
    // A clip dragged ahead of the play head has no voice there any more; one that used to sound behind the play head
    // but was moved forward would otherwise play on until its file ended. (At the clip's own start the scheduler
    // starts it afresh, so an old voice of it must end here as well.)
    const auto over = [at] (const Clip& clip) { return at <= (double) clip.start || at >= (double) clip.end(); }; // (at its end: cut short behind the play head)
    const auto end = [&out, &added] (int channel, int key) {
        NoteEvent off;
        off.type = NoteEvent::Type::off;
        off.channel = channel;
        off.key = key;
        off.sampleOffset = 0;
        out.add (off);
        ++added;
    };
    for (std::size_t i = 0; i < song.playlist.size(); ++i) // (once per snapshot while playing)
    {
        const auto& clip = song.playlist[i];
        if (clip.kind != ClipKind::audio || clip.channel < 0 || clip.channel >= (int) song.channels.size())
            continue;
        const auto key = audioClipKey (i);
        if (over (clip))
        {
            if (voices == nullptr && sounding (context, clip.channel, key) == 1)
                end (clip.channel, key);
            continue;
        }
        if (clip.length <= 0)
            continue;
        const auto plays = clipPlaysInSong (song, clip, zoneEnd);
        const auto voice = sounding (context, clip.channel, key);
        if (! plays && clip.start >= zoneEnd && voice == 1) // moved onto a muted track: its voice does not go on there
        {
            NoteEvent off;
            off.type = NoteEvent::Type::off;
            off.channel = clip.channel;
            off.key = key;
            off.sampleOffset = 0;
            out.add (off);
            ++added;
        }
        if (! plays || voice != 0)
            continue;
        if (resumeAudioClipAt (song, clip, i, at, tps, out))
            ++added;
    }
    // (the same for the clips the sounding voices play, given: each once)
    for (int k = 0; voices != nullptr && k < voiceCount; ++k)
    {
        const auto [channel, key] = voices[k];
        const auto i = (std::size_t) (key - audioClipKeyBase);
        if (key < audioClipKeyBase || i >= song.playlist.size())
            continue;
        const auto& clip = song.playlist[i];
        if (clip.kind != ClipKind::audio || clip.channel != channel || clip.channel >= (int) song.channels.size() || ! over (clip))
            continue;
        auto twice = false;
        for (int j = k - 1; j >= 0 && voices[j].channel == channel && ! twice; --j)
            twice = voices[j].key == key;
        if (! twice && sounding (context, channel, key) == 1)
            end (channel, key);
    }
    return added;
}
} // namespace lynx
