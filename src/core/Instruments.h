#pragma once

#include <cmath>

#include <atomic>

// Built-in instruments: synthesized drums and synth, and a sampler. They let the
// DAW make sound before plugin hosting exists and play imported projects.
// Everything has fixed capacity: noteOn/render never allocate.

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <limits>
#include <vector>

#include "core/Song.h"

namespace lynx
{
struct LiveInput;
struct HardwareOutput;
}

namespace lynx
{
namespace vfx
{
class Processor;
}
class ShifterStock; // core/TimeStretch.h

// Gains a sampler's voices take from outside, per sample (round 190z: FPC's pad envelopes, layer pan and FPC's choke,
// which FL steps on the voice's own tick grid). `voice` is the sampler's voice slot (0…15). Audio thread, no
// allocation, no lock.
class VoiceShaper
{
public:
    virtual ~VoiceShaper() = default;
    virtual void voiceStarted (int voice) noexcept = 0;  // a note started in the slot (a stolen slot starts again)
    virtual void voiceReleased (int voice) noexcept = 0; // its note ended
    // the left / right gain of the voice's next sample; false: the voice is over (it stops before this sample)
    virtual bool voiceGains (int voice, float& left, float& right) noexcept = 0;
};

class Instrument
{
public:
    virtual ~Instrument() = default;

    virtual void prepare (double sampleRate) noexcept = 0;
    virtual void noteOn (int key, float velocity) noexcept = 0;
    // Starts the note already `startSeconds` in (only meaningful for samples; others ignore it).
    virtual void noteOnAt (int key, float velocity, double /*startSeconds*/) noexcept { noteOn (key, velocity); }
    virtual void noteOff (int key) noexcept = 0;
    // Issue #446 (round 190wc): whether a Playlist audio clip's voice (its key, audioClipKey) still sounds here, not fading
    // out. The rack asks it when Playlist mutes change while playing: a clip un-muted under the song position starts again
    // mid-way only where it does not sound. Instruments that never play clips answer true (nothing to start).
    virtual bool clipSounding (int /*key*/) const noexcept { return true; }
    // Round 190yt (FL's Mono, channelpoly::Mode::voiceLife): 1 when a voice started by this key still sounds (held or in
    // its release, not being stolen), 0 when none does (key −1: none), −1 when the instrument cannot tell (the channel's
    // Mono then follows the held keys, as before revision 17)
    virtual int keySounding (int /*key*/) const noexcept { return -1; }
    virtual void allNotesOff() noexcept = 0;
    // A cut group's "cut" (another note of the group starts): the sound stops; a Patcher's VFX nodes keep the notes
    // they hold, as FL's do (round 165d: FL's Arpeggiator script on a "cut itself" Patcher keeps arpeggiating a chord
    // whose notes start apart [EXEC: FL render, REA_rodada165d §4])
    virtual void cut() noexcept { allNotesOff(); }
    // FL's Options › Project › "Fast declick for cut groups" (REA round 167h §3): a cut voice fades out in 2 ms
    virtual void setFastDeclick (bool /*fast*/) noexcept {}
    // the project's panning law (Song::panTriangular, FL's Options › Project › Panning law; REA round 167j §1)
    virtual void setPanTriangular (bool /*triangular*/) noexcept {}
    // Song::flPluginLevels (round 190ad): a hosted plugin sends its notes' velocities as FL's wrapper does
    virtual void setFlWrapperVelocity (bool /*on*/) noexcept {}
    // A note on a given MIDI channel (0…15), from a MIDI Out channel routed to this one's MIDI input port. Only
    // hosted plugins see the channel; the others play it as a plain note.
    virtual void noteOnMidi (int key, float velocity, int /*midiChannel*/) noexcept { noteOn (key, velocity); }
    virtual void noteOffMidi (int key, int /*midiChannel*/) noexcept { noteOff (key); }
    // what arrives on MIDI port `port` (a MIDI Out on that port): a plugin takes it as noteOnMidi; a Patcher sends it
    // to the nodes cabled to its "MIDI port N" pin (round 162)
    virtual void noteOnPort (int /*port*/, int key, float velocity, int midiChannel) noexcept { noteOnMidi (key, velocity, midiChannel); }
    virtual void noteOffPort (int /*port*/, int key, int midiChannel) noexcept { noteOffMidi (key, midiChannel); }
    // A short MIDI message (program change, bank select…) for the next block. Only hosted plugins take it.
    virtual void midiMessage (const std::uint8_t* /*bytes*/, int /*size*/) noexcept {}
    // A MIDI controller's pitch wheel on this channel (round 162, issue #9), already scaled by the channel's pitch
    // range (FL's Misc › Pitch range, ±2 semitones by default): every sounding and new note is bent by `semitones`
    // until the wheel moves again. Audio thread. Hosted plugins get the raw MIDI pitch bend instead (midiMessage).
    // Round 173d: FL's native generators have no wheel input of their own; the wheel moves the channel's pitch (the
    // voice's Final.Pitch, REA_rodada164e / 167a) and each generator follows it as it follows the PITCH knob (its own
    // "Bend range" control does not scale it: FL renders bit-identical with it at max). So by default the rack keeps
    // the wheel here (wheelCents) and adds it to the channel's pitch; engines with a wheel of their own override this.
    virtual void pitchBend (float semitones) noexcept { wheel = std::isfinite (semitones) ? semitones * 100.0f : 0.0f; }
    // the wheel the rack adds to this channel's pitch (cents; 0 for an engine that bends by itself)
    float wheelCents() const noexcept { return wheel; }
    // The channel's pitch as it stands now, in cents: its PITCH knob + fine tune + the main pitch (issue #14). Audio
    // thread, before every render. Native engines take these at note on (configure / setNextNoteExpression) and ignore
    // it; a hosted plugin turns it into MIDI pitch bend (FL's wrapper: pitch bend range).
    virtual void setLivePitch (float /*cents*/) noexcept {}
    // The same, split: `knob` = the PITCH knob (cents, what configure() gave the engine as the channel's pitch), `rest` =
    // fine tune + main pitch (what setNextNoteExpression adds to each note). FL's generators follow both on their
    // sounding notes (round 167a, REA_rodada167a §1: a +200 knob or main pitch move retunes a held note at once); the
    // native engines that do override this, the others (and hosted plugins) get setLivePitch (knob + rest).
    virtual void setChannelPitchNow (float knob, float rest) noexcept { setLivePitch (knob + rest); }
    // A controller (CC 0…127, `value` 0..1) played live into a native instrument (the mod wheel is CC 1). Ignored by
    // engines without MIDI controllers; hosted plugins get the raw message (midiMessage).
    virtual void controlChange (int /*cc*/, float /*value*/) noexcept {}
    // UI thread, before the instrument reaches the audio thread: a sampler whose sample is stretched keeping its pitch
    // allocates its per-voice pitch shifters (keys transpose it without changing its length, like FL's Stretch modes).
    virtual void prepareKeyShift (double /*sampleRate*/) {}
    // Round 190gn (A1): before prepareKeyShift, the rack's shifter stock and how many shifters to make now (the voices the
    // song can shift at once, at most 8); the others come from the stock the first time a voice needs one. Without a
    // stock, prepareKeyShift makes all 8 as before.
    virtual void useShifterStock (std::shared_ptr<ShifterStock> /*stock*/, int /*makeNow*/) {}
    // The most seconds one note's voice can sound on this instrument (a sampler playing its sample once to the end; +inf
    // when a loop, zones or a held pad can keep it longer). The song analysis of the shifters.
    virtual double longestVoiceSeconds() const noexcept { return std::numeric_limits<double>::infinity(); }
    // How many pitch shifters the instrument holds now (memory diagnostics, tests)
    virtual int pitchShiftersHeld() const noexcept { return 0; }

    // The channel's pan (−1..1) and linear volume behind the gains of the next render() calls. Audio thread, before
    // every chunk. For an instrument that pans its parts around the channel's pan (FPC's pads, round 190q).
    virtual void setChannelLevels (float /*pan*/, float /*volume*/) noexcept {}
    // The sampler's voices take their gains from `shaper` too (null = none; the shaper outlives the instrument's use
    // of it). Before the first note. Other instruments ignore it.
    virtual void setVoiceShaper (VoiceShaper* /*shaper*/) noexcept {}
    // Adds (does not overwrite) n samples into left/right, with the gains already applied.
    virtual void render (float* left, float* right, int n, float gainLeft, float gainRight) noexcept = 0;
    // Automated parameter (plugins). 0..1. Audio thread.
    virtual void setParameter (int /*index*/, float /*value*/) noexcept {}
    // Round 190jg (sample-accurate automation): whether the instrument takes parameter changes inside a chunk (a hosted
    // CLAP or VST3 plugin), and one such change, `offset` samples into the chunk the renderer is about to render (after
    // the chunk's setParameter values; offsets ascending per parameter). Audio thread.
    virtual bool takesTimedParameters() const noexcept { return false; }
    virtual void setParameterAt (int /*index*/, float /*value*/, int /*offset*/) noexcept {}
    // A hosted plugin's parameter value now (0..1; −1 = unknown), for a Patcher parameter output (round 171b). Audio thread.
    virtual float parameterValue (int /*index*/) const noexcept { return -1.0f; }
    // Latency the instrument introduces (plugins), in samples. For PDC.
    virtual int latencySamples() const noexcept { return 0; }
    // "Slide" note: sounding notes glide to `key` over `samples`, without retriggering. Ignored if unsupported.
    virtual void slideTo (int /*key*/, float /*cents*/, float /*samples*/) noexcept {}
    // FL's channel Porta / Mono for this instrument (round 168l, core/ChannelPoly.h): whether the rack's porta can start
    // its voices from the previous note's pitch (its voices take HostSlide::pendingGlide() at note on) and whether its
    // sounding voice can follow a Mono channel's notes (slideTo). Engines that do neither: the rack retriggers instead.
    virtual bool followsChannelPorta() const noexcept { return false; }
    virtual bool followsSlides() const noexcept { return followsChannelPorta(); }
    // Round 190w (FL 2026's playback locator in the channel settings' sample display, What's New 21138): where the
    // newest sounding voice reads, as a fraction 0..1 of its played region in play order (a reversed voice from the
    // region's end); -1 when no voice sounds. Any thread. Only LYNX's Sampler reports it.
    virtual float playPosition() const noexcept { return -1.0f; }
    // Audio clip: fades and in-clip position of the next note (before noteOn), in samples.
    // FL 2026's clip pitch (round 167k): the next audio clip note's own transposition, shifted keeping its length;
    // setClipShift (UI thread, before prepareKeyShift) asks for the pitch shifters even without "keep pitch"
    virtual void setNextClipPitch (float /*semitones*/) noexcept {}
    // the next audio clip's stretch (FL 2026's clip stretch, round 167l): its audio lasts that many times longer
    virtual void setNextClipStretch (float /*stretch*/) noexcept {}
    virtual void setClipShift (bool) {}
    virtual void setNextClipFades (float /*elapsed*/, float /*remaining*/, float /*fadeIn*/, float /*fadeOut*/, std::uint16_t /*shape*/ = 0,
                                  float /*inTension*/ = 0.0f, float /*outTension*/ = 0.0f) noexcept {}
    // Audio clip envelopes (round 190gi, core/ClipEnvelope.h): the next clip note plays envelope `index` of the song's
    // table from clip tick `tick` (before noteOn); and, every block, the table of the snapshot that plays (null: none)
    // with the ticks per sample. The voice keeps only the index: the table is the one handed in for the block it renders.
    virtual void setNextClipEnvelope (int /*index*/, double /*tick*/) noexcept {}
    virtual void setClipEnvelopes (const std::vector<ClipEnvelope>* /*table*/, double /*ticksPerSample*/) noexcept {}
    // Pan, fine tuning and "porta" (inverts the channel's porta) of the next note (called right before
    // noteOn). Ignored if unsupported.
    virtual void setNextNoteExpression (float /*pan*/, float /*cents*/, bool /*porta*/ = false) noexcept {}
    // The next note's volume factor (FL's echo delay, REA round 146b); false when the instrument does not scale its
    // voices (the caller then scales the velocity).
    virtual bool setNextNoteGain (float /*gain*/) noexcept { return false; }
    // The next note's Mod X / Y (0..1, 0.5 = none; the note's own, moved by the echo delay and the key / velocity
    // tracking, REA round 151), called right before noteOn; and the release velocity of the next noteOff (0..1),
    // right before it. Ignored if unsupported (hosted plugins: FL's wrapper MIDI options).
    virtual void setNextNoteModulation (float /*modX*/, float /*modY*/) noexcept {}
    virtual void setNextNoteRelease (float /*velocity*/) noexcept {}
    // The next note's own fine pitch (cents, the piano roll's, without the channel's tuning; issue #63), called right
    // before noteOn. Hosted plugins send it as FL's wrapper does (core/HostNotePitch.h: the key it rounds to, the rest as
    // the VST3 note's tuning); native engines take it with the channel's in setNextNoteExpression.
    virtual void setNextNoteFinePitch (float /*cents*/) noexcept {}
    // Playback stopped: the held notes stop (hosted plugins may send "All Notes Off" or only those notes' note offs:
    // FL's wrapper option). The panic button: everything stops (a hosted plugin may also be reset).
    virtual void transportStopped() noexcept { allNotesOff(); }
    // Playback started (FL resets its generators: a MIDI Out sends its bank, patch and controls again).
    virtual void transportStarted() noexcept {}
    virtual void panic() noexcept { allNotesOff(); }
    // FL's "Reset plugins on transport" (round 167k: FL resets every plugin it registered, generators included —
    // FUN_012b8620 adds each opened plugin to the list FUN_012b5210 resets). The Sampler / audio clip channels are not
    // plugins in FL and keep their voices; a plugin generator stops its voices, a hosted plugin is also reset (with its
    // wrapper's "Reset plugin when FL Studio resets").
    virtual void transportReset() noexcept { panic(); }
    // Channel settings (sampler, synth). UI thread, on every snapshot; the instrument stores them
    // so the audio thread can read without waiting.
    virtual void configure (const ChannelDef&, double /*bpm*/) noexcept {}
    // A new instrument, configured and not yet playing (UI thread): it may take its settings now, so the first
    // block or note does not build them on the audio thread.
    virtual void settleNew() {}
    // Control output ("controller" instruments), 0..1. Audio thread.
    virtual float controlOutput (int /*output*/) const noexcept { return 0.0f; }
    // Round 190qz: whether that output has sent a value yet. FL's controllers send a value to their links only when it
    // changes, so before the first one the target keeps its own value (an Envelope Controller before its first note:
    // REA_rodada162e, "sent only when it changes"). The rack then leaves the target alone (an automation value of NaN).
    virtual bool controlSent (int /*output*/) const noexcept { return true; }
    // the program the instrument plays when a note can select it (Transistor Bass's sequencer: the note's key), −1
    // otherwise; the editor follows it as FL's does (round 169g2)
    virtual int selectedProgram() const noexcept { return -1; }
    // Song position (ticks) at the start of the block, for the global LFOs. Audio thread.
    virtual void setSongPosition (double /*ticks*/) noexcept {}
    // Round 190y8: whether the song plays in the block about to render, and the project's PPQ: FL calls a native
    // generator once per tick of it then (Sawer revision 13). Audio thread, every block, before setSongPosition.
    virtual void setSongPlaying (bool /*playing*/, int /*ppq*/) noexcept {}
    // The tempo (BPM) of the block about to render while the tempo can move (tempo automation, tempo markers; round
    // 190hq), 0 when it is the project's own. Audio thread, before setSongPosition.
    virtual void setSongTempo (double /*bpm*/) noexcept {}
    // Round 190zj (round 190zf's owner decision D7 b): which of the three transport calls above the engine reads. The rack
    // makes only those, every block (core/RackRenderer.cpp renderChannel; a Patcher's graph for its nodes), so an engine
    // that ignores the transport pays nothing for it, stopped or playing; one that reads all three can take them as one
    // call (transportAsOne: setTransport, same order and values). Each engine answers transportNeeds() with the calls its
    // own overrides read (default: all three one by one, as before); the answer is asked once, at the first block, and
    // kept (transportCalls()), so skipping the others changes nothing the engine does (tests/Transport190zjTests.inc
    // checks every instrument kind against its overrides).
    enum TransportCalls : std::uint8_t
    {
        transportNone = 0,
        transportTempo = 1,    // setSongTempo
        transportPlaying = 2,  // setSongPlaying
        transportPosition = 4, // setSongPosition
        transportAll = 7,
        transportAsOne = 8     // with transportAll: one setTransport call in place of the three
    };
    virtual std::uint8_t transportNeeds() const noexcept { return transportAll; }
    // transportNeeds() as first asked (audio thread; one relaxed byte load per block after the first)
    std::uint8_t transportCalls() noexcept
    {
        auto use = transportUse.load (std::memory_order_relaxed);
        if (use == 0xff)
            transportUse.store (use = transportNeeds(), std::memory_order_relaxed);
        return use;
    }
    // Round 190zj (D7): the rack's memo of the transport it last sent (core/RackRenderer.cpp renderChannel). `serial`
    // names the chunk's transport (RackRenderer::transportSerial: a new one whenever tempo, playing, PPQ or position
    // change, so every playing chunk). True: the same serial as sent before, the engine has seen it again after its
    // last render (or twice in a row) and did not render since (its channel rested in the last chunk) — the calls would
    // change nothing (every engine's transport state is a function of its last two calls and the renders between them)
    // and the rack skips them; every other case sends, and remembers. Audio thread (the thread rendering the channel).
    bool transportRepeats (std::uint64_t serial) noexcept
    {
        if (serial != sentSerial)
        {
            sentSerial = serial;
            transportSettled = false;
            return false;
        }
        if (! transportSettled || ! restedLastChunk)
        {
            transportSettled = true;
            return false;
        }
        return true;
    }
    bool restedLastChunk = false; // (set by the rack each chunk: the channel was skipped as idle, nothing rendered)
    // the three calls in one (transportAsOne): setSongTempo (bpm), setSongPlaying (playing, ppq), setSongPosition (ticks)
    virtual void setTransport (double bpm, bool songPlays, int ppqOfSong, double ticks) noexcept
    {
        setSongTempo (bpm);
        setSongPlaying (songPlays, ppqOfSong);
        setSongPosition (ticks);
    }
    // Issue #187 (round 190ik): the block's tempo over the song's own (tempo automation, pattern Tempo events, a dragged
    // tempo) and whether the tempo can move while the song plays. A warped sample (stretched to its beats at the song's
    // tempo) follows it: its voices read it that much faster or slower, keeping their pitch through their shifters when
    // the channel keeps the pitch. Called at the start of every block, before its notes. Audio thread.
    virtual void setTempoRatio (double /*ratio*/, bool /*moves*/) noexcept {}
    // No voice sounding: render would only produce silence (the mixer skips the channel until a note arrives).
    virtual bool idle() const noexcept { return false; }
    // Issue #496 (round 190xm): how many voices it mixes now — notes held and voices still releasing, each until its
    // release has ended —, as FL's POLY readout counts its voice pool (REA 190oa R1); −1: it doesn't count them (the
    // rack counts the keys held and released until the channel's tail dies away). Audio thread, after render().
    virtual int voicesSounding() const noexcept { return -1; }
    // Issue #493 (round 190xm, core/ClipFollow.h): the Playlist's audio clips changed while playing: each voice of a
    // Playlist clip (key audioClipKeyBase + previous index o, o < count) takes the key of its clip now (to[o] >= 0) or
    // clipfollow::goneKey (o), and a gone clip's voice ends there (its declick; clipfollow::elsewhere: as
    // at a jump of the play head). Instruments that never play Playlist clips have nothing to do. Audio thread, no allocation.
    virtual void moveClipKeys (const std::int32_t* /*to*/, int /*count*/) noexcept {}
    // whether a voice plays Playlist clip key `key` now (not ending): 1 / 0, −1 = it doesn't say (core/ClipFollow.h)
    virtual int clipKeySounding (int /*key*/) const noexcept { return -1; }
    // Round 192e (#493): the Playlist clip keys its voices play now (not ending), the first `max` of them written to `keys`;
    // returns how many there are, also past `max`. An instrument that doesn't say (clipKeySounding −1) has none.
    virtual int soundingClipKeys (int* /*keys*/, int /*max*/) const noexcept { return 0; }
    // Round 190yj (190xx's item 4 with 190xm's clip follow): a voice that plays Playlist clip key `fromKey` now plays
    // `toKey` (a Slice behind the play head: the right piece reads on from where the left one stopped, so the voice goes
    // on, as in FL, instead of ending and the right piece starting again). Audio thread, no allocation.
    virtual void handOverClipKey (int /*fromKey*/, int /*toKey*/) noexcept {}
    // Round 192e (#493): the voices that play Playlist clip key `key` take that clip's edges from here on, as a note-on
    // gives them (setNextClipFades): a voice that a piece of the clip started goes on as the whole clip's after an Undo
    // of Split at silence, and ends with the clip's own fade-out. Audio thread, no allocation.
    virtual void reshapeClipKey (int /*key*/, float /*elapsed*/, float /*remaining*/, float /*fadeIn*/, float /*fadeOut*/,
                                 std::uint16_t /*shape*/, float /*inTension*/, float /*outTension*/) noexcept {}
    // Round 190ts: as Effect::setStoppedSleep (a generator Patcher's graph may sleep; asleep, idle() says so)
    virtual void setStoppedSleep (bool /*on*/) noexcept {}
    // Issue #502 (round 190yt, ChannelDef::engineRev 17 on): the Misc tab's Levels adjustment Mod X / Mod Y offsets as an
    // automation clip has them in this block (−1…1, FL's −256…256 / 256). FL adds them to the channel's Mod X / Y knob in
    // one place (FUN_00fea140: (knob + offset) / 256 on sampler-type channels), the same value the knob's own automation
    // moves, so an engine takes them through its Mod X / Y knob path. Called every block while a clip drives either
    // (only then); configure() keeps applying the saved offsets as before. Audio thread, no allocation.
    virtual void setLevelModOffsets (float /*modX*/, float /*modY*/) noexcept {}
    // The notes it sent out in its renders since the last call (a hosted plugin's MIDI output, FL's wrapper "Output
    // port", round 149): fills `out` with up to `max` and returns how many.
    struct MidiOutNote
    {
        int key = 60;
        float velocity = 0.0f; // 0 = note off
    };
    virtual int takeMidiOutput (MidiOutNote* /*out*/, int /*max*/) noexcept { return 0; }
    // Short MIDI messages it sends on its MIDI port (a Dashboard's controls and program, round 165): audio thread;
    // each one packed as status | data1 << 8 | data2 << 16 (a 0xC0 / 0xD0 status has no data 2). Fills `out` with up
    // to `max` and returns how many; the rest wait for the next call.
    virtual int takeMidiMessages (std::uint32_t* /*out*/, int /*max*/) noexcept { return 0; }
    // Hardware MIDI outputs (round 190jl, FL's Options › MIDI › Output "Port"): a MIDI Out channel (and a plugin's MIDI
    // output) whose port an output device has sends what it plays to that device. The rack switches the capture on for
    // the chunk (audio thread, before the chunk's render), the instrument keeps each short message with its sample in the
    // chunk (the samples it rendered before it) and the rack takes them after the chunk. `source` = the live MIDI input
    // the message came from (0 = none: the song, the UI), so a device's own input is not sent back to it.
    struct HardwareMidi
    {
        std::int32_t sample = 0;
        std::uint8_t size = 0, source = 0;
        std::array<std::uint8_t, 3> bytes {};
    };
    virtual void setHardwareMidi (bool /*on*/) noexcept {}
    virtual int takeHardwareMidi (HardwareMidi* /*out*/, int /*max*/) noexcept { return 0; }
    // GitHub #198 (round 190ks): the notes a hosted plugin plays from its own window (pads or keys clicked in it) and sends
    // on its MIDI output, so a take records them on its channel. The rack switches the capture on for the chunk (audio
    // thread, before the chunk's render) while a take records; the instrument keeps each note on / off it sent itself —
    // not the echo of a note it was sent (a "MIDI thru" plugin): a note on of a key it was sent within the last 50 ms is
    // an echo, and so is the note off of a key whose note on was one — with its sample in the chunk; the rack takes them
    // after the chunk.
    struct OwnNote
    {
        std::int32_t sample = 0;
        std::uint8_t key = 60, midiChannel = 0;
        float velocity = 0.0f; // 0 = note off
    };
    virtual void setRecordOwnNotes (bool /*on*/) noexcept {}
    virtual int takeOwnNotes (OwnNote* /*out*/, int /*max*/) noexcept { return 0; }
    // the live MIDI input of the noteOn / noteOff / midiMessage calls that follow, until it is set again (NoteEvent::source,
    // 0 = none; the rack sets it around a live event and puts it back to 0)
    virtual void setNoteSource (int /*source*/) noexcept {}
    // Extra outputs to other mixer inserts (a generator Patcher's extra "To LYNX" outputs, REA_rodada141): the rack
    // calls beginChunk (n) before a chunk's render() calls, which then also add each extra output's audio (gains
    // applied) into auxOutputData (k, side) from the chunk's start; auxOutputTrack (k) = the insert it feeds.
    virtual void beginChunk (int /*n*/) noexcept {}
    // A generator Patcher holding a Hardware Insert (round 165c): the device's buses for this chunk (null: offline) and
    // where the chunk starts in the callback piece. The rack calls it after beginChunk.
    virtual void setHardwareIo (const LiveInput* /*in*/, HardwareOutput* /*out*/, int /*offset*/) noexcept {}
    virtual int auxOutputCount() const noexcept { return 0; }
    virtual int auxOutputTrack (int /*k*/) const noexcept { return -1; }
    virtual const float* auxOutputData (int /*k*/, int /*side*/) const noexcept { return nullptr; }
    // A VFX channel / node (round 164b, core/Vfx.h): its note processor (null for every other instrument)
    virtual vfx::Processor* noteProcessor() noexcept { return nullptr; }
    // The next note's colour group (0…15, FL's note colours; called right before noteOn): a Patcher passes it to its
    // VFX nodes (VFX Color Mapper, VFX Envelope). Ignored by the others.
    virtual void setNextNoteColour (int /*colour*/) noexcept {}
    // A property of the sounding voices of `key` changes while they sound (VFX Envelope, round 164b): `prop` is a
    // vfx::Prop (0 velocity 0..1 — the voice's volume relative to its note-on velocity is value / velocity at
    // note-on —, 1 pitch in cents from the key, 2 pan −1..1, 3 Mod X, 4 Mod Y). Ignored if unsupported.
    virtual void voiceProperty (int /*key*/, int /*prop*/, float /*value*/) noexcept {}
    // Issue #108 (MPE, core/Mpe.h): a played note's own expression changing while it sounds — `prop` a vfx::Prop
    // (pitch: the note's own cents, `baseCents` the channel's tuning on top; modX = timbre, modY = pressure, 0..1).
    // Native engines take it as a voice property; a hosted plugin sends it on the note's member channel.
    virtual void noteExpression (int key, int prop, float value, float baseCents) noexcept
    {
        voiceProperty (key, prop, prop == 1 /* vfx::Prop::pitch */ ? value + baseCents : value);
    }
    // The same for a voice that arrived on MIDI port `port` (a Channel Rack VFX's output, round 165c): a Patcher passes
    // it to what that port reaches; hosted plugins cannot take it (MIDI has no per-voice properties).
    virtual void voicePropertyPort (int /*port*/, int /*key*/, int /*prop*/, float /*value*/, int /*midiChannel*/) noexcept {}
    // What a generator Patcher's VFX nodes send to its "To LYNX" MIDI ports (round 165c): note ons / offs and voice
    // properties, played on those ports at the next chunk's start. Audio thread.
    struct PortEvent
    {
        int port = 0, key = 60, channel = 0;
        int prop = -1;        // ≥ 0: a voice property (vfx::Prop) with `value`; −1: a note on (value = velocity > 0) or off
        float value = 0.0f;
        float pan = 0.0f, cents = 0.0f, modX = 0.5f, modY = 0.5f, release = 0.5f;
    };
    virtual int takePortEvents (PortEvent* /*out*/, int /*max*/) noexcept { return 0; }

    // Note identity (round 190ej, NoteEvent::noteId; 0 = none): the note the next noteOn / noteOnAt starts and the note
    // the next noteOff ends. The rack sets each right before the call and clears it right after, so an instrument's own
    // calls (allNotesOff's loops, a note on releasing its key first) never see one. FL gives every note its own voice:
    // of two overlapping notes of one key on one channel, the first note's end ends only its own voice (FL 2026 [EXEC:
    // /R renders of 21 generators, round 190ej]). An instrument that keeps voices by note stores startingNoteId() in
    // the voice and ends, at a note off, only the voices endsVoice() accepts; an off without an id (a live key, the
    // rack's Mono / Max polyphony releases) ends every voice of its key, as before.
    void setNextNoteId (std::uint32_t id) noexcept { onNoteId = id; }
    void setNextNoteOffId (std::uint32_t id) noexcept { offNoteId = id; }

protected:
    std::uint32_t startingNoteId() const noexcept { return onNoteId; }
    std::uint32_t endingNoteId() const noexcept { return offNoteId; }
    bool endsVoice (int voiceKey, std::uint32_t voiceNoteId, int key) const noexcept
    {
        return voiceKey == key && (offNoteId == 0 || voiceNoteId == offNoteId);
    }

private:
    float wheel = 0.0f; // (pitchBend's default)
    std::atomic<std::uint8_t> transportUse { 0xff }; // (round 190zj: transportNeeds() once asked; 0xff: not yet)
    std::uint64_t sentSerial = 0; // (round 190zj: transportRepeats)
    bool transportSettled = false;
    std::uint32_t onNoteId = 0, offNoteId = 0;
};

// The FL generators that keep one sounding note per key (FL 2026 [EXEC: /R renders, round 190ej]: Kepler, Kepler Exo,
// MiniSynth, PoiZone, Sawer): a second note of a held key takes the key over, and a note off ends the key's sound
// only when it is the end of the note that took the key last (the earlier note's end does nothing). Per key: the
// note that holds it. Audio thread, fixed storage.
class KeyOwners
{
public:
    void start (int key, std::uint32_t id) noexcept
    {
        if (key >= 0 && key < 128)
            owner[(std::size_t) key] = id;
    }
    // a note off of `key` with note id `id` (0 = none: always) ends the key's sound
    bool ends (int key, std::uint32_t id) const noexcept
    {
        return id == 0 || key < 0 || key >= 128 || owner[(std::size_t) key] == 0 || owner[(std::size_t) key] == id;
    }

private:
    std::array<std::uint32_t, 128> owner {};
};

// Audio of an already-decoded sample (loaded off the audio thread). Short samples
// live in the vectors; long ones live in a memory-mapped cache file (the OS reads
// from disk on demand) and use the `mapped*` pointers.
struct SampleData
{
    std::vector<float> left, right; // empty right = mono
    double sampleRate = 44100.0;
    // the file's own loop (WAV smpl chunk, first loop): frames [loopStart, loopEnd), −1 = none
    std::int64_t loopStart = -1, loopEnd = -1;
    // a WAV's cue points / regions (their starts, ascending) and ACID beat count (0 = none): what FL hands a plugin as
    // the sample's regions and beats (Fruity Granulizer's slices and tempo sync)
    std::vector<std::int64_t> markerStarts;
    // issue #316 (round 190st): the same cue points with their labels (labl, else note) and region ends (ltxt; end ==
    // start for a plain marker), sorted by start: what FL 2026 draws on a Playlist audio clip and names in its
    // "Select region" menu
    struct FileMarker
    {
        std::int64_t start = 0, end = 0;
        std::string name;
        bool isRegion() const noexcept { return end > start; }
        bool operator== (const FileMarker&) const = default;
    };
    std::vector<FileMarker> fileMarkers;
    float acidBeats = 0.0f;
    // round 190ey (live check 190ew SMP-1 / SMP-7): the file's slice markers (FL's ACID "strc" list, its entries after the
    // first; 0 = none) and its sample format (bits per sample, 0 = unknown; float or integer), as FL's Sampler page shows them
    int sliceMarkers = 0;
    int bitsPerSample = 0;
    bool floatData = false;
    // a sample FL's precomputed effects were applied to (core/SamplePrecompute.h): it holds only the played region,
    // which was [cropFrom, cropTo] of the file (fractions); the sampler maps its Start / End knobs into it
    bool cropped = false;
    double cropFrom = 0.0, cropTo = 1.0;

    const float* mappedLeft = nullptr;
    const float* mappedRight = nullptr; // nullptr = mono
    std::size_t mappedFrames = 0;
    std::shared_ptr<const void> mapping; // owner of the mapping

    bool isMapped() const noexcept { return mappedLeft != nullptr; }
    std::size_t frames() const noexcept { return isMapped() ? mappedFrames : left.size(); }
    const float* leftData() const noexcept { return isMapped() ? mappedLeft : left.data(); }
    const float* rightData() const noexcept
    {
        if (isMapped())
            return mappedRight != nullptr ? mappedRight : mappedLeft;
        return right.empty() ? left.data() : right.data();
    }
    bool isStereo() const noexcept { return isMapped() ? mappedRight != nullptr : ! right.empty(); }
};

// Offline rendering (export) in progress. Instruments that, like FL's plugins, have separate render-quality settings
// switch to them while it is set (Sytrus: oversampling and envelope accuracy, REA_rodada31 §1.2); they read it in
// prepare()/configure(), so set it before preparing the graph for the render and clear it afterwards.
void setOfflineRendering (bool on) noexcept;
bool offlineRendering() noexcept;
// An export is rendering, at whatever quality (issue #138): setOfflineRendering() is only on with the Export window's
// "HQ for all plugins", so an instrument that must wait for data another thread is still loading (LYNX Soundfont's
// font) asks this instead. Set for the whole of an offline render; never while playing live.
void setRenderInProgress (bool on) noexcept;
bool renderInProgress() noexcept;
// FL's "HQ for all plugins" during an export (REA round 134): effects with an HQ switch use HQ whatever it is set to.
void setHqForAllPlugins (bool on) noexcept;
bool hqForAllPlugins() noexcept;
// Round 190jg: automation reaches hosted CLAP / VST3 plugins at its own sample inside a chunk (Settings › Plugins; on by
// default). Off: once per chunk (up to 128 samples while automation plays), as before.
void setSampleAccurateAutomation (bool on) noexcept;
bool sampleAccurateAutomation() noexcept;
// The built-in synth renders up to four voices side by side (round 190gp; the same samples as one voice at a time,
// which `false` restores: for tests and A/B runs).
void setSynthVoiceLanes (bool on) noexcept;
bool synthVoiceLanes() noexcept;

// Where the song is, for hosted plugins (tempo-synced effects, LFO/volume shapers, arpeggiators read the host's
// transport): the renderer publishes it at the start of each chunk it renders.
struct HostTimeline
{
    std::atomic<double> tick { 0.0 };          // song position in LYNX ticks (ppq per quarter note)
    std::atomic<double> loopStart { 0.0 }, loopEnd { 0.0 }; // the playback loop in LYNX ticks (round 151: "Send loop position")
    std::atomic<bool> looping { false };
    std::atomic<double> bpm { 120.0 };
    std::atomic<double> sampleRate { 44100.0 };
    std::atomic<bool> playing { false };
    std::atomic<int> beatsPerBar { 4 };
    std::atomic<int> beatUnit { 4 }; // (round 190fg: the meter's denominator)
    // round 169c (issue #32): the chunk's tempo in ticks per sample (0 = stopped) and a count raised for each chunk.
    // A generator is called once per stretch between its notes, so one chunk can be several plugin blocks: each block
    // reports the position where it starts (tickAt), not the chunk's start again. Before, every block of a chunk said
    // the same position, so a synced sequencer / arpeggiator / LFO saw the song stand still and jump back (it went
    // out of time or restarted its step).
    std::atomic<double> ticksPerSample { 0.0 };
    std::atomic<std::uint64_t> chunk { 0 };
    // Issue #199 (round 190od): where the position wraps while it plays (the pattern's end in Pattern mode, the loop's
    // or the song's end in Song mode) and where it goes on from; wrapAt = 0: none. A chunk that runs over that point
    // is one chunk, so a block that starts after the wrap (the pattern's first note: the generator's block is split
    // there) said "the pattern's end + a few samples" and the next chunk jumped back to the start: Vital re-anchored
    // its synced chorus / LFOs a block into the note instead of at it. It now says where the song went on.
    std::atomic<double> wrapAt { 0.0 }, wrapTo { 0.0 };
    // Issue #356 (round 190te): the position went back (a wrap) since playback started. tickLate reads it: the audio of a
    // slot that is late by more than the time since the wrap is still from before it.
    std::atomic<bool> passedWrap { false };
    std::atomic<std::int64_t> dueNs { 0 }; // round 192a: when a live block's sound is needed (core/LiveDeadline.h); 0 = not said
    double tickAt (int sampleOffset) const noexcept
    {
        const auto start = tick.load (std::memory_order_relaxed);
        const auto tps = ticksPerSample.load (std::memory_order_relaxed);
        const auto at = start + (double) sampleOffset * tps;
        const auto wrap = wrapAt.load (std::memory_order_relaxed);
        // (half a sample's leeway: the scheduler puts the wrap's events on the nearest sample)
        if (wrap > 0.0 && tps > 0.0 && start < wrap && at >= wrap - 0.5 * tps)
            return wrapTo.load (std::memory_order_relaxed) + std::max (0.0, at - wrap);
        return at;
    }
    // Issue #356 (round 190te): the position of the audio a slot gets `late` samples behind the song (the delay
    // compensation holds it back by that much): tickAt `late` samples earlier. Stopped (no tempo per sample) or
    // late <= 0: tickAt itself. Before the song's start it says a position below 0 (as a count-in, round 190ll); after a
    // wrap (a pattern's or the loop's end) the late audio is still the pass before, so it says where that pass was.
    double tickLate (int sampleOffset, int late) const noexcept
    {
        const auto tps = ticksPerSample.load (std::memory_order_relaxed);
        if (late <= 0 || tps <= 0.0)
            return tickAt (sampleOffset);
        const auto start = tick.load (std::memory_order_relaxed);
        const auto at = start + (double) (sampleOffset - late) * tps;
        const auto wrap = wrapAt.load (std::memory_order_relaxed);
        const auto to = wrapTo.load (std::memory_order_relaxed);
        if (wrap > 0.0 && start < wrap && at >= wrap - 0.5 * tps)
            return to + std::max (0.0, at - wrap);
        if (wrap > to && start >= to && at < to && passedWrap.load (std::memory_order_relaxed))
            return std::max (to, wrap - (to - at)); // (a delay longer than the loop: its start)
        return at;
    }
};
HostTimeline& hostTimeline() noexcept;
// Where in the current chunk the plugin block this thread is about to process starts (samples). Set by the hosted
// generator around its blocks and read by its play head; 0 everywhere else (effects get the whole chunk).
void setHostBlockOffset (int samples) noexcept;
int hostBlockOffset() noexcept;
// Issue #356 (round 190te, a LYNX extra: core/LatencyTransport.h): how late the audio of the effect slot this thread is
// about to process is against the song (samples: the delay compensation of the slots before it on its insert and of
// the insert's input). The renderer sets it around each slot while the extra is on; 0 everywhere else.
void setHostLatencyShift (int samples) noexcept;
int hostLatencyShift() noexcept;
// The song position (LYNX ticks) the play head of hosted plugins says on this thread: the block's start
// (hostBlockOffset), as late as the slot's audio (hostLatencyShift)
double hostPlayHeadTick() noexcept;

// A hosted generator's sample position within the renderer's chunk (round 169c): render() is called for consecutive
// stretches of the chunk, so the offset of each stretch is the sum of the ones before it in the same chunk.
struct HostBlockClock
{
    std::uint64_t seenChunk = ~std::uint64_t { 0 };
    int offset = 0;
    int start (std::uint64_t chunk) noexcept
    {
        if (chunk != seenChunk)
        {
            seenChunk = chunk;
            offset = 0;
        }
        return offset;
    }
    void advance (int samples) noexcept { offset += samples; }
};

// The keys a hosted plugin was sent a note on for, per MIDI channel (round 169c, issue #32). Stopping or jumping sends
// each of them a note off: a VST3 plugin never gets All Notes Off (CC 123) or All Sound Off (CC 120), because VST3 has
// no MIDI controller events (a CC reaches a VST3 plugin only as a parameter the plugin maps it to, and most synths
// map neither), so the notes sounding before a jump kept playing under the ones started after it.
struct HostedKeys
{
    std::array<std::array<std::uint64_t, 2>, 16> bits {};
    void set (int channel, int key, bool on) noexcept
    {
        if (channel < 0 || channel > 15 || key < 0 || key > 127)
            return;
        auto& word = bits[(std::size_t) channel][(std::size_t) (key >> 6)];
        const auto bit = std::uint64_t { 1 } << (key & 63);
        word = on ? (word | bit) : (word & ~bit);
    }
    bool held (int channel, int key) const noexcept
    {
        return channel >= 0 && channel < 16 && key >= 0 && key < 128
               && ((bits[(std::size_t) channel][(std::size_t) (key >> 6)] >> (key & 63)) & 1u) != 0;
    }
    bool any() const noexcept
    {
        for (const auto& c : bits)
            if (c[0] != 0 || c[1] != 0)
                return true;
        return false;
    }
    // calls noteOff (channel 0..15, key) for every held key, then forgets them
    template <typename NoteOff>
    void releaseAll (NoteOff&& noteOff) noexcept
    {
        for (int ch = 0; ch < 16; ++ch)
            for (int key = 0; key < 128; ++key)
                if (held (ch, key))
                    noteOff (ch, key);
        bits = {};
    }
};

// `sample` is only used by the sampler; without a sample the sampler is silent.
// The Sampler's Gain knob (SamplerSettings::gainDb) as a factor: dB clamped to -24..+24, exactly 1 at 0 dB.
float samplerGain (float db) noexcept;

std::unique_ptr<Instrument> makeInstrument (InstrumentKind kind, std::shared_ptr<const SampleData> sample = nullptr);

// Multi-sample sampler: each zone with its sample already loaded (nullptr = missing file).
struct LoadedZone
{
    SampleZone zone;
    std::shared_ptr<const SampleData> sample;
};
std::unique_ptr<Instrument> makeZonedSampler (std::vector<LoadedZone> zones);

// Cheap, deterministic white noise (xorshift), identical on every platform.
struct Noise
{
    std::uint32_t state = 0x12345678u;

    float next() noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (float) (std::int32_t) state * (1.0f / 2147483648.0f);
    }
};
} // namespace lynx
