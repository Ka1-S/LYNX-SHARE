#pragma once

// Converts a pattern's notes into events with an exact sample offset within
// an audio block. Runs on the audio thread: no allocation, no locks.

#include <array>
#include <bitset>
#include <cstdint>
#include <vector>

#include "core/PatternRange.h"
#include "core/Song.h"

namespace lynx
{
// Audio clip events carry the clip's own "key" (above the MIDI range): the end of a clip stops only the voice that clip
// started. Two clips of the same channel overlapping (FL's crossfaded vocal comps) both play, as in FL (REA_rodada107 §5).
constexpr int audioClipKeyBase = 128;
constexpr int audioClipKey (std::size_t playlistIndex) noexcept { return audioClipKeyBase + (int) (playlistIndex % 1000000u); }
namespace clipfollow
{
// Issue #493 (round 190xm, core/ClipFollow.h): the key a voice of a Playlist clip that is gone takes (no clip has it)
constexpr int goneKey (int previousIndex) noexcept { return audioClipKeyBase + 1000000 + (previousIndex % 1000000); }
// Match::to of a clip that is gone, and of one that is still there but starts at another place (round 192e): that one's voice
// ends as at a jump of the play head (3 ms). A clip's end takes longer: under the new voice it reached 1.7 times one voice.
constexpr std::int32_t gone = -1, elsewhere = -2;
} // namespace clipfollow

constexpr float noOffLength = -2.0f; // NoteEvent::lengthTicks of a note that gets no "off" (round 190tc)

struct NoteEvent
{
    enum class Type : std::uint8_t { on, off, slide, choke, control, voiceProp }; // slide: glides the sounding notes to `key`; choke: cut group
    // voiceProp (round 165c): a VFX's voice property changing while its note sounds (on a port: `port`, `colour`),
    // `key` the note's key, `prop` the vfx::Prop, `velocity` the value
    // control (live MIDI input only, round 162): `key` = CC number 0…127, controlPitchBend or controlPressure;
    // `velocity` = the value, 0..1 (the pitch wheel: -1..1, 0 = centre)
    // controlProgram (round 165c): a program change, `velocity` = program / 127
    static constexpr int controlPitchBend = 128, controlPressure = 129, controlProgram = 130;

    int sampleOffset = 0;   // 0 .. numSamples-1 within the block
    Type type = Type::on;
    int channel = 0;
    int key = 60;           // audio clips: audioClipKey (the clip's playlist index), so a clip's end stops only its voice
    float velocity = 0.0f;
    double startSeconds = 0.0; // audio clips: where the sample starts playing from
    float pan = 0.0f;          // -1..1, from the note
    float cents = 0.0f;        // note's fine pitch
    float slideSamples = 0.0f; // slide: glide duration
    bool porta = false;        // the note inverts the channel's porta
    bool echo = false;         // a repeat of the channel's echo delay (FL's generated voices: not in the Mono list, round 168l)
    // slide: the arpeggiator's own Slide step (round 190pi) — it glides the arpeggio's voice to its next key and moves
    // nothing else (a slide note of the song still moves the voice's velocity, pan and Mod X / Y, issue #236)
    bool arpGlide = false;
    // audio clips: fades (in samples) and the position within the clip when the note starts
    float clipElapsed = 0.0f, clipRemaining = 0.0f, fadeIn = 0.0f, fadeOut = 0.0f;
    // bit 0: the fade-in is a crossfade (FL's S curve, clipops::crossfadeCurve), bit 1: the fade-out (round 166e);
    // bit 2: the audio clip itself is reversed (FL 2026's clip reverse, round 167k)
    // bits 3 / 4: the fade-in / fade-out is an equal-power comp crossfade (Clip::fadeCurve, round 177c)
    // bits 5 / 6 (round 189i, FL's per-clip edge declicker): no declick at the clip's start / end (FL's declicker choice
    // Disabled, or Automatic where the clip joins its neighbour seamlessly); bits 7 / 8: the start / end is a manual fade
    // (FL's fade flags bits 0 / 1: no declick there, a sharp cut when its fade is 0)
    std::uint16_t fadeShape = 0;
    float fadeInTension = 0.0f, fadeOutTension = 0.0f; // FL's raw fade tensions (clipops::fadeTensionCurve)
    // audio clips: FL 2026's clip pitch in semitones (keys 7/8): a pitch shift that keeps the length (round 167k)
    float clipPitch = 0.0f;
    // audio clips: FL 2026's clip stretch (the audio plays that many times longer; round 167l)
    float clipStretch = 1.0f;
    // audio clips, round 190gi (core/ClipEnvelope.h): the clip's envelope (an index into Song::clipEnvelopes; −1 = none
    // or flat) and the clip time (ticks) where the note starts in it
    std::int32_t clipEnvelope = -1;
    double clipEnvTick = 0.0;
    // the note's Mod X / Y (0..1, 0.5 = none) and, on its "off", its release velocity (0..1) — REA round 151
    float modX = 0.5f, modY = 0.5f, release = 0.5f;
    // the note's level factor (a Layer's VOL and crossfade, round 164): the instrument scales the voice when it can,
    // else the velocity is scaled
    float gain = 1.0f;
    std::uint8_t prop = 0;  // voiceProp: the vfx::Prop
    // a live note from an MPE controller (issue #108, core/Mpe.h): its "on" brings its own `cents`, `modX` and `modY`
    // (the live queue ignores them otherwise), and a live voiceProp is that note's expression changing as it sounds
    bool expression = false;
    std::int8_t colour = 0; // the note's colour group 0…15 (FL's note colours: VFX Color Mapper, round 164b)
    // a live note / control (round 190jl): the MIDI input it came from (AudioEngine's input number, 0 = none), so a MIDI
    // Out channel does not send a device's own input back to it (core/Instruments.h HardwareMidi)
    std::uint8_t source = 0;
    // A VFX channel (round 164b): −1 = an ordinary note; −2 = one its processor takes (it goes nowhere else); N ≥ 0 =
    // what the processor sent on MIDI port N (only the routes on that port take it)
    std::int16_t port = -1;
    // a scheduled note's "on" (round 169d): the ticks from it to the note's "off" (0 = not known), for ScheduledNotes;
    // −1: a note of no length on a generator (its channel's next note ends it, round 190oz); noOffLength (−2): one on FL's
    // Sampler, which never gets an "off" (round 190tc, core/NoLength.h)
    float lengthTicks = 0.0f;
    // The note's identity (round 190ej): ScheduledNotes gives each scheduled note's "on" a number and its "off" the same
    // one (0 = none: a live key, an arpeggio, a VFX's output). FL gives every note its own voice and ends that voice at
    // the note's end, so of two overlapping notes of one key on one channel the first "off" ends only its own voice
    // (FL 2026 [EXEC: /R renders, round 190ej]); the instruments that keep voices by note use it (Instrument::setNextNoteId).
    std::uint32_t noteId = 0;
};

// Fixed-capacity buffer. Events beyond capacity are dropped
// (and counted), never allocate.
class EventBuffer
{
public:
    static constexpr int capacity = 2048;

    void clear() noexcept { count = 0; dropped = 0; }
    void add (const NoteEvent& e) noexcept;
    void sortByOffset() noexcept;

    int size() const noexcept { return count; }
    void resize (int n) noexcept { count = n < 0 ? 0 : n < count ? n : count; } // (shrinks only)
    int droppedCount() const noexcept { return dropped; }
    const NoteEvent& operator[] (int i) const noexcept { return events[(std::size_t) i]; }
    NoteEvent& at (int i) noexcept { return events[(std::size_t) i]; }
    const NoteEvent* begin() const noexcept { return events.data(); }
    const NoteEvent* end() const noexcept { return events.data() + count; }

private:
    std::array<NoteEvent, capacity> events {};
    int count = 0;
    int dropped = 0;
};

// The song's notes that started and the end each one started with (round 169d, issue #32 follow-up 2). FL keeps a
// note's "off" once the note starts: a note deleted, moved or made longer while it sounds, or left behind when the
// pattern changes, still ends where it was going to (FL 2026 [SHOT] r169d f13–f16: C5 deleted while playing, still
// sounding at +150 ms and +550 ms, gone after its end; f17–f20: a new pattern added while it sounds, the same).
// LYNX's schedulers emit each "off" from the notes as they are now, so such a note got none and hung until Stop.
// Audio thread: process() takes a block's scheduled events (sorted). An "off" the scheduler emits ends the sounding
// note of its channel and key that ends there; a note whose "off" has not come two samples after its end (the
// schedulers' rounding) gets one there; any other "off" (a note edited in behind the play head, or made shorter or
// longer while it sounds) is dropped, so it cannot end another voice of that key. Audio clips (keys ≥ 128) pass.
class ScheduledNotes
{
public:
    static constexpr int capacity = 4096;
    // the schedulers round a note's "on" and "off" to samples: an "off" within this of a note's end is that note's,
    // and a note whose "off" has not come this long after its end gets its own
    static constexpr double matchSamples = 3.0, dueSamples = 2.0;

    void clear() noexcept
    {
        count = 0;
        heldCount = 0;
        overflow = false;
        clock = 0.0;
    }
    // (the ids keep counting across clear(): an "off" sent after a stop or a jump never matches a new note's voice)
    void process (EventBuffer& events, int numSamples, double tps) noexcept;
    // The sounding notes of (channel, key) end `offsetTicks` into the next process() block at the latest. False when
    // none sounds. (A launched clip cut off, core/ClipLauncher.h.)
    bool shorten (int channel, int key, double offsetTicks) noexcept
    {
        auto found = false;
        for (int k = 0; k < count; ++k)
            if (auto& entry = entries[(std::size_t) k]; entry.channel == channel && entry.key == key)
            {
                entry.end = std::min (entry.end, clock + offsetTicks);
                found = true;
            }
        return found;
    }
    // channels inserted, removed or moved: from[c] = the old index of channel c (−1 = a new channel)
    void moveChannels (const std::vector<int>& from) noexcept;
    // Issue #399 (round 190vd): the channels flagged in `channels` (maxChannels entries, non-zero = taken) move here from
    // another renderer that played them (render-ahead's two parts, core/RenderAhead.h): this ledger forgets its own notes of
    // those channels and takes `from`'s, their ends moved onto this clock. The renderer that played a channel's notes is
    // the one that knows them; without this, notes the part rendered ahead had started were never ended once the channel
    // came back to the live renderer (a chord deleted while the pattern wrapped kept sounding, its keys lit).
    void adoptChannels (const ScheduledNotes& from, const char* channels, int channelCount) noexcept;
    // the notes of the flagged channels are forgotten (their sound was ended: RackRenderer::silenceChannels)
    void forgetChannels (const char* channels, int channelCount) noexcept;
    int sounding() const noexcept { return count; }
    int heldSteps() const noexcept { return heldCount; }

private:
    struct Entry
    {
        int channel = 0, key = 0;
        double end = 0.0; // on `clock`; +inf = its "off" comes from the scheduler only
        std::uint32_t id = 0; // the note's identity (NoteEvent::noteId), which its "off" gets too
    };
    std::array<Entry, capacity> entries {};
    int count = 0;
    // FL's held step notes (round 190oz, REA_rodada190oz §5): a step note on a generator (an "on" with lengthTicks < 0)
    // sounds until its channel's next note starts; then its "off" comes on that note's sample, before it. One per channel.
    std::array<Entry, 1024> held {};
    int heldCount = 0;
    bool overflow = false; // a note could not be kept: every "off" passes until the next clear()
    double clock = 0.0;    // ticks played since clear()
    std::uint32_t nextId = 1; // (round 190ej: 1 … 2^24 − 1; the top byte is left for NoteEcho's repeats, noteEchoId)
};

// The identity of the `repeat`-th echo (1 …) of the note `id` (FL's echo delay plays each repeat as a voice of its own)
constexpr std::uint32_t noteEchoId (std::uint32_t id, int repeat) noexcept
{
    return id == 0 ? 0u : (id & 0xffffffu) | ((std::uint32_t) (repeat & 0xff) << 24);
}

inline double ticksPerSample (double bpm, double sampleRate) noexcept
{
    return bpm * ppq / (60.0 * sampleRate);
}

// An audio clip's "on" note as the song plays it at the clip's start (its key, gain, pan, fades in samples, pitch, stretch,
// declick bits, where its file starts): the Scheduler's, and the Playlist's clip Preview through the clip's channel
// (round 190ey, live check 190ew PL-3). `tps` = ticks per sample.
NoteEvent audioClipNote (const Song& song, const Clip& clip, std::size_t clipIndex, double tps) noexcept;
// Issue #493 (round 190xm, core/ClipFollow.h): after the Playlist's audio clips changed while playing, at startTick (the
// block's first sample): each audio clip in progress that plays in the song and whose voice does not sound
// (sounding (context, channel, key) == 0; −1 = not this renderer's channel, left alone) starts there, mid-way, as a
// start of playback starts it; each audio clip already over (cut or trimmed before the play head) whose voice still
// sounds gets its "off". Returns how many events it added (unsorted).
// Round 192e: `voices` (if given) are all the clip voices that sound, as channel and key: a clip already over is asked about
// only when one of them plays it, not each clip of the Playlist (1,500 clips: a sixth more work in the first block after
// an edit than 0.1.35.1 did).
struct ClipVoice
{
    int channel = -1, key = -1;
};
int followClipsAt (const Song& song, double startTick, double ticksPerSampleValue, EventBuffer& out, std::int64_t songLength, bool wrap,
                   int (*sounding) (void* context, int channel, int key), void* context, const ClipVoice* voices = nullptr,
                   int voiceCount = 0) noexcept;

// Generates the pattern's events (playing in a loop) in the interval [startTick, startTick + numSamples * tps).
// A note starting at t generates "on" at t and "off" at t + length.
void schedulePatternLoop (const Pattern& pattern,
                          std::int64_t patternLength,
                          double startTick,
                          int numSamples,
                          double ticksPerSampleValue,
                          EventBuffer& out,
                          float swing = 0.0f,
                          const std::vector<ChannelDef>* channels = nullptr,
                          bool chase = false,
                          double linearOrigin = -1.0,
                          std::uint32_t chanceSeed = 0,
                          bool fill = false) noexcept;
// `chanceSeed` (round 187c): Song::chanceSeed, for the notes with Chance or a Velocity Range (core/NoteChance.h).
// `fill` (round 190pm): Fill on, for the notes with a Fill / Not fill Condition (core/NoteConditions.h; live playback only).
// `linearOrigin` >= 0 (round 170e5, Loop record off in Pattern mode): the pattern plays once from that transport tick,
// every note (also those past `patternLength`) and no repeat; before it nothing plays.
// `chase` (both schedulers): playback starts at startTick and FL's Settings › Audio › "Play truncated notes on
// transport" is on (FLEngine FUN_011e7470, REA_rodada167j §2): the notes that started before startTick and still
// sound there start on the block's first sample, with what is left of their length.
// The range the transport loops over: in Song mode the Playlist's loop region, or else the whole song (FL plays the
// song in a loop: at its end the position goes back to the start, issue #4). Pattern mode: none (end <= start); the
// pattern loop is the position modulo the pattern length.
struct PlaybackLoop
{
    double start = 0.0, end = 0.0;
    bool active() const noexcept { return end > start; }
};
// (songStart > 0: Performance mode, the song loops back to its Start marker)
PlaybackLoop playbackLoop (bool songMode, double loopStart, double loopEnd, double songLength, double songStart = 0.0) noexcept;

// Round 190us (queue item 134; round 190uq's note "plugins still see the one-bar loop in an empty song"): how live
// playback's transport runs in Song mode, so hosted plugins are told what plays. `live`: the app's playback (a renderer
// with the engine's LiveInput), not an export, whose plugins keep seeing what they always did (an export's output must
// not change). `runsOn`: the position never wraps: an empty song (core/SongWrap.h), the Clip-launch layout past the
// song's end, a linear recording or a real-time bounce. `noLoopRegion`: the loop region is played through (a recording
// punching on it, a bounce).
struct HostRun
{
    bool live = false, runsOn = false, noLoopRegion = false;
    patternrange::Range range {}; // Pattern mode, live: the Piano roll's time selection plays (round 192e)
};
// The position hosted plugins see (their play head): within the pattern in Pattern mode, within the song in Song
// mode, so plugins synced to the host follow the loop like in FL instead of counting on forever (round 190us: on past
// the song's end while live playback runs on: `run.runsOn`).
double hostPositionTick (const Song& song, double tick, std::int64_t songLength, HostRun run = {}) noexcept; // songLength = song.songLength()
// Issue #199 (round 190od): where that position wraps while it plays (the pattern's end in Pattern mode; the loop's
// end, or the song's end without a loop region, in Song mode) and where it goes on from, in the same terms. at = 0: none.
// (round 190us, live: the loop's end only while the region loops — Song::loopPlays —, the song's end while the loop
// switch is off, none while the position runs on)
struct HostPositionWrap
{
    double at = 0.0, to = 0.0;
};
HostPositionWrap hostPositionWrap (const Song& song, std::int64_t songLength, HostRun run = {}) noexcept;
// Whether plugins are told the transport loops (and the loop's points): an export's view: a loop range (Song::hasLoop);
// live Song mode (round 190us): the region loops (Song::loopPlays) and isn't played through.
bool hostLooping (const Song& song, HostRun run = {}) noexcept;

// Index built once per snapshot so scheduleSong doesn't scan every note on every block:
// song length and the longest note of each pattern. Requires notes sorted by start.
struct ScheduleIndex
{
    // Where the song's time wraps for the scheduler, the automation and the tempo: the song's length, or the end of a
    // looped time selection that reaches past it (issue #324, round 190se: a selection longer than the song played its
    // clips again every song length inside it, a one-shot four times a bar; FL 2026 plays the selection once, silent
    // after the song's last clip). scheduleIndexLength() below.
    std::int64_t songLength = 0;
    std::vector<std::int64_t> maxNoteLength; // per pattern
    std::vector<std::int64_t> patternLength; // per pattern: effectiveLength, the period of a long clip's repeats
    std::int64_t maxShift = 0;               // the largest channel time shift (FL's Misc › Shift), ticks
    // per Playlist clip: the next clip of the same pattern by start (the same start: later in the list), -1 = none or
    // not a pattern clip (Song::patternClipTakeover, issue #158)
    std::vector<int> nextOfPattern;
    // Round 190gp: the Playlist's clips by time, so a block visits only the clips it can reach instead of every clip.
    // Bucket b holds, in Playlist order, the clips whose [start, end + 1] meets [b · bucketTicks, (b + 1) · bucketTicks)
    // (the first bucket also every clip that starts before 0, the last every clip that reaches past it). Round 190ys: the
    // automation clips are in none (nothing that visits the buckets plays them).
    // bucketTicks 0 = none (every clip is visited, as before). `clipCount`: the Playlist it was built for.
    std::int64_t bucketTicks = 0;
    std::size_t clipCount = 0;
    std::vector<std::uint32_t> bucketFirst; // bucket b's clips: bucketClips[bucketFirst[b] … bucketFirst[b + 1])
    std::vector<std::uint32_t> bucketClips;
    // Round 190zh (a324c5): the Playlist's automation clips on the main swing (FL 0x40000001), in Playlist order. Empty:
    // every note takes Song::swing, as before
    std::vector<std::uint32_t> swingClips;
};

// Round 190zh: the main swing at song tick `tick` (Song::swing's 0…1) — its clips by the rule of every target (the clip
// that plays, else the last one that ended, else Song::swing; Song::targetValueAt), the value by FL's law
// (fltarget::swingAmount: FL's 0…128). Without clips (or index), Song::swing.
float swingAt (const Song& song, const ScheduleIndex* index, double tick) noexcept;

// FL's pattern clip takeover (Song::patternClipTakeover, issue #158): the song tick from which Playlist clip `clipIndex`
// starts no more notes — the start of the first later clip of its pattern that plays (on any track; the same start:
// the clip later in the list wins). Muted clips, clips on muted tracks and Performance-mode zone clips take nothing
// over. Max = never (the option off, not a pattern clip, no later clip). With an index built from this song, O(1) in
// the usual case; without one, a scan of the Playlist.
std::int64_t patternClipStopsAt (const Song& song, std::size_t clipIndex, const ScheduleIndex* index = nullptr) noexcept;

// When a note plays (ticks within its pattern) and for how long: the swing (with the channel's swing mix), FL's
// Misc › Time › Shift and Gate (REA round 146b). c = the note's channel (nullptr: only the swing).
struct PlayedTiming
{
    std::int64_t start = 0, length = 1;
};
PlayedTiming playedTiming (const Note& note, float swing, const ChannelDef* c) noexcept;

// The largest Misc › Shift of the channels, in ticks.
std::int64_t maxChannelShift (const std::vector<ChannelDef>& channels) noexcept;

// Round 190wv (Song::tempoRev 1): while one lives on this thread, the blocks scheduled start between two samples of
// tick / tps's grid (a moving tempo held per FL tick: RackRenderer::planTempoSegments), and an event's sample counts from
// the block's own start. Without one, a block starts on a whole sample of tick / tps (one tempo; tempoRev 0).
struct ScopedTickFrame
{
    explicit ScopedTickFrame (bool on) noexcept;
    ~ScopedTickFrame() noexcept;
    ScopedTickFrame (const ScopedTickFrame&) = delete;
    ScopedTickFrame& operator= (const ScopedTickFrame&) = delete;

private:
    bool was;
};

ScheduleIndex makeScheduleIndex (const Song& song);
// ScheduleIndex::songLength of a song: max (songLength(), loopEnd) while the time selection loops (loopPlays()), else
// songLength(). The transport keeps the position inside [loopStart, loopEnd) then, so nothing wraps inside the selection.
std::int64_t scheduleIndexLength (const Song& song) noexcept;

// Generates the Playlist's events (playing the whole song in a loop). Each pattern clip
// plays the pattern's notes that fall in [offset, offset + length), the pattern repeating along a clip longer than
// it when stretchedClipsLoop() (LYNX extra, issue #25; off = FL: once); notes are cut at the end of the clip. With Song::playTruncatedNotes, a note that started before the offset plays from the clip's start. Audio clips trigger the channel's sample at the start and stop at the end.
// `resume` = playback started or jumped to startTick: audio clips that were already
// in progress at that point start in the middle, on the first sample of the block.
void scheduleSong (const Song& song,
                   double startTick,
                   int numSamples,
                   double ticksPerSampleValue,
                   EventBuffer& out,
                   bool resume = false,
                   const ScheduleIndex* index = nullptr,
                   bool wrap = true,
                   bool chase = false,
                   bool fill = false) noexcept; // (round 190pm: Fill on, for the notes' Conditions)
// The Playlist while clips of the grid hold tracks (Clip-launch workflow, core/ClipLauncher.h). As scheduleSong, except: on a
// `taken` track nothing starts (the ends of what was sounding still come), and on a `givenBack` track what is in
// progress at startTick starts there, in the middle.
constexpr int scheduleMaskTracks = 500;
using TrackMask = std::bitset<scheduleMaskTracks>;
// Round 190un (issue #381): the audio clips of the channels marked in `channels` that are in progress at startTick start
// there, in the middle, as at a start of playback — their channel's instrument was just built anew (its new stretch) while
// they played, and the old one's voices are gone. Only those starts (the block's other events are scheduleSong's);
// `skipTracks`: tracks whose Playlist clips are silent (taken by the clip grid).
void scheduleResumedAudio (const Song& song, const std::vector<std::uint8_t>& channels, double startTick, int numSamples,
                           double ticksPerSampleValue, EventBuffer& out, const ScheduleIndex* index = nullptr, bool wrap = true,
                           const TrackMask* skipTracks = nullptr) noexcept;
// One audio clip in progress at `at` (a tick of the clip's own timeline) started there, in the middle, on the block's first
// sample (as a start of playback resumes it); `key` its voice key (its Playlist index, a grid slot's). False when it is
// not in progress there.
bool resumeAudioClipAt (const Song& song, const Clip& clip, std::size_t key, double at, double ticksPerSampleValue, EventBuffer& out) noexcept;
void scheduleSongAround (const Song& song, const TrackMask& taken, const TrackMask& givenBack, double startTick, int numSamples,
                         double ticksPerSampleValue, EventBuffer& out, bool resume, const ScheduleIndex* index, bool wrap,
                         bool chase, bool fill = false) noexcept;
// Issue #446 (round 190wc): the Playlist's mutes changed while playing (a track muted, un-muted or soloed, a clip muted with
// the Mute tool). Each audio clip in progress at startTick that the song no longer plays gets its "off" on the block's
// first sample, and each one it plays again that does not sound starts there, in the middle, as a start of playback
// would start it. `sounding (context, channel, key)`: 1 its voice sounds, 0 it does not, -1 the channel is not this
// renderer's (left alone). Notes of pattern clips end where they were going to (core/Scheduler.h ScheduledNotes, FL).
// Returns how many events it added (unsorted).
int followPlaylistMutes (const Song& song, double startTick, double ticksPerSampleValue, EventBuffer& out, const ScheduleIndex* index, bool wrap,
                         int (*sounding) (void* context, int channel, int key), void* context, const TrackMask* skipTracks = nullptr) noexcept;
// What the Playlist's mutes are now (track mutes, clip mutes, a comping audition): two songs that play the same clips have
// the same value. RackState::build keeps it; the renderer compares it with the snapshot it played before.
std::uint64_t playlistMuteSignature (const Song& song) noexcept;

// One clip played once where it is (no song loop), its events in the block (not sorted): Performance mode's passes.
// Round 190pm: `pass` = the clip's loops played before this one (a launched clip's), for its notes' Conditions; `fill` = Fill on.
void scheduleSingleClip (const Song& song, const Clip& clip, std::size_t clipIndex, double startTick, int numSamples, double tps,
                         EventBuffer& out, const ScheduleIndex* index = nullptr, std::int64_t pass = 0, bool fill = false) noexcept;
// (wrap = false: the song plays once and is silent past its end — audio recording without a loop region, round 163)
} // namespace lynx
