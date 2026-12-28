#pragma once

// The Export window's choices (FL's "WAV rendering" window, interpreted; docs/analise/REA_rodada84.md) and the parts of
// exporting that are plain logic: what song copy is rendered (song / pattern / selection, repeated N times, with a tail),
// what happens to the tail (cut / leave / wrap into the start), normalising, mono, which inserts or channels become
// stems, and how the options are remembered. No JUCE here: the engine side is engine/Exporter.*.

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "core/Song.h"

namespace lynx
{
class DelayLine;
}

namespace lynx::exportopts
{
enum class Format : int
{
    wav,
    mp3,
    ogg,
    flac,
    // owner decision D5 (round als190ka-export): AIFF (16 / 24-bit integer, JUCE's writer) and AAC in an MPEG-4 (.m4a)
    // container, encoded by the operating system's own AAC encoder (engine/AacEncoder.h: Media Foundation on Windows,
    // AudioToolbox on macOS; none on Linux, where M4A is not offered). FL's render window has an M4A box (bit 9 of its
    // LastExportedFormats mask, REA round 139); AIFF is LYNX's own. Appended, so the remembered numbers stay what they were.
    aiff,
    aac
};
constexpr int formatCount = 6;

enum class TailMode : int
{
    cut,   // stop exactly at the end (loops)
    leave, // keep the tail after the end until it is silent (songs)
    wrap   // render the tail and mix it into the start, keeping the exact length (seamless loops)
};

enum class Range : int
{
    song,      // the Playlist arrangement
    pattern,   // the current pattern
    selection  // the Playlist's time selection (its loop region)
};

enum class Stems : int
{
    none,
    mixerTracks, // one file per insert that gets sound (FL's "Split mixer tracks")
    channels,    // one file per Channel Rack channel that plays something (each heard through its mixer path)
    channelsDry  // round 177d (pain point 35, LYNX's own): the same, but each channel's insert goes straight to the
                 // Master: no sends, no group/bus inserts after it (the "instruments only" stems)
};

enum class DitherMode : int
{
    none,
    tpdf,   // ±1 LSB triangular noise
    shaped, // the same with 2nd-order noise shaping (pushes the noise to the highs) = FL's "Dithering" box
    // round 190zu-C (E-dither ce698a; export-only, saved in the export settings, never in .lynx): Live's Rectangular, and a
    // psychoacoustic shaper (Wannamaker's F-weighted filter, core/Dither.h; not POW-r)
    rectangular,
    psycho
};
// the core dither kind of a mode other than none (core/Dither.h DitherKind: tpdf 0, shaped 1, rectangular 2, psycho 3)
constexpr int ditherKindOf (DitherMode m) noexcept { return m == DitherMode::none ? -1 : (int) m - 1; }

enum class Channels : int
{
    stereo,
    monoMerged,
    monoLeft,
    monoRight,
    // Issue #289 (round 190sw, a LYNX extra; FL Studio renders stereo only): one file with a channel per device output, as
    // the inserts' hardware output targets (Mixer › output box) and the Master's own target fill them; WAV, FLAC or AIFF
    // (core/HardwareOutput.h hardwareExportLayout). Stems stay stereo.
    hardwareOutputs,
    // Issue #289 (round 190ya, a LYNX extra): the N-channel Master's channels as one file (Song::masterChannels; a stereo
    // Master: the stereo mix). WAV: WAVE_FORMAT_EXTENSIBLE with the layout's speaker mask (core/Surround.h channelMask, the
    // channels in the mask's order); FLAC (up to 8) and AIFF: the Master's own order. Stems stay stereo.
    masterChannels
};

struct Options
{
    Format format = Format::wav;
    int wavBits = 24;          // 16, 24 (integer) or 32 (float)
    int flacBits = 24;         // 16 or 24
    int flacLevel = 5;         // compression 0 (fastest) .. 8 (smallest)
    int mp3Kbps = 320;         // constant bitrate
    // Round 190yw (audit G-audioExport:3.0 "no MP3 VBR"): −1 = constant bitrate (mp3Kbps, as before); 0..9 = LAME's
    // variable bitrate (lame_set_VBR vbr_default) at that quality (0 best / biggest, 9 smallest; LAME's -V0..-V9). Saved
    // ("mp3Vbr") only when it is on, so settings saved before read and write the same.
    int mp3Vbr = -1;
    int oggKbps = 256;         // nominal bitrate
    int aiffBits = 24;         // 16 or 24 (integer; JUCE's AIFF writer has no float)
    int aacKbps = 192;         // M4A (AAC-LC): 96, 128, 160 or 192 (what Windows' AAC encoder takes)
    double sampleRate = 44100.0;
    // Round 190zb_c (G-audioExport a89d48): off by default, as FL. FL's render window has one "Dithering" box, hint
    // "Dithered 16Bit output", unticked in its form (TRenderForm QualityDitherBox, no Checked); FLEngine FUN_00ee7d90
    // builds the saved "Dither" bit from that box and FUN_00eec630 reads it back with the box's state as the default.
    // Before, LYNX used TPDF + noise shaping at 16 and 24 bits. Settings saved before (no "ditherV") that still hold that
    // old default are read as off; a dither chosen in the window stays.
    DitherMode dither = DitherMode::none;
    // Round 190zb_c (G-audioExport e3c13c): FL's Quality › "Resampling" (QualityInterpolationCombo, hint "Interpolation
    // method for sampler channels"; saved as "Interpolation"): the sampler channels' interpolation for the render, FL's
    // index 1 linear, 2 Hermite, 3..9 sinc 16..512 points (core/FlResampler.h). Default 5 = 32-point sinc, what the
    // render always used. Saved ("resampling") only when changed.
    int resampling = 5;
    TailMode tail = TailMode::leave;
    double maxTailSeconds = 12.0; // leave / wrap: the tail stops earlier when the sound ends
    // Issue #508 (round 190yr, LYNX's own; REAPER's negative render start, FL has none): seconds of digital silence written
    // before the music in every file (0 = none, FL's way). Saved ("leadSilence", only when set).
    double leadSeconds = 0.0;
    Range range = Range::song;
    int loops = 1;                 // how many times the range plays (1..16)
    Stems stems = Stems::none;
    bool stemsIncludeMaster = false; // with stems: also the full mix
    // FL 2026 26.1.6 (#22573, round 190vt QW-F10): "Split mixer tracks" › Current — also the stem of FL's Current track (what
    // the track it takes in gives after its effects); off by default. Saved ("stemsCurrent"). `currentSource`: that track (the
    // Mixer's, AudioEngine::getCurrentTrackSource; −1 / 0 = the Master), set by the export, not saved.
    bool stemsIncludeCurrent = false;
    int currentSource = -1;
    bool normalize = false;          // peak to 0 dBFS
    bool masterEffects = true;       // the Master insert's effects
    // FL's "Enable insert effects" (on by default; WAVRenderForm InputFXBox, REA round 167j §4): off = the inserts'
    // effect slots (not the Master's) are bypassed for the render
    bool insertEffects = true;
    bool trimPdc = true;             // drop the silence the delay compensation adds at the start
    // FL's "HQ for all plugins" (REA round 134): engines with a separate render quality use it and HQ switches are
    // forced on; off = the export uses the same (draft) quality as playback, so it matches what was heard
    bool hqAllPlugins = true;
    // "Plugin warm-up" (round 155): hosted plugins get silent, discarded audio before the render until they have
    // settled (fresh instances: bridged plugins / background loading apply their state late), so the file does not
    // start with half-loaded effects
    bool pluginWarmUp = true;
    bool showWhenDone = false;       // FL's "Show file(s) when complete": the file manager opens on the result
    // FL's "Disable maximum polyphony" (on by default; REA round 139, FLEngine FUN_00d1a…: every channel's Max
    // polyphony is set to 0 for the render): the channels' polyphony limits are lifted in the exported song
    bool disableMaxPolyphony = true;
    // more formats written from the same render (FL's WAV / MP3 / OGG / FLAC / M4A boxes can be ticked together, LYNX adds
    // AIFF): a mask of `1 << Format`, besides `format` (whose settings window shows); 0 = only `format`
    std::uint32_t moreFormats = 0;
    // Round 190zz-b (G-audioExport e3c13c): FL 2026's MID box in the render form's Output format row (between FLAC and M4A;
    // File › Export › "MIDI file..." opens the same form with it ticked; LastExportedFormats bit 7, flMidiBit): the song's
    // notes as a Standard MIDI File (engine/MidiFileIo saveSong / savePattern, File › Export › MIDI file's writer).
    // 0 = no MIDI file (as before), 1 = MID alone (the notes only, nothing rendered: `format` is kept for next time),
    // 2 = a .mid as well, beside the audio file(s), same name. Saved ("midiFile") only when set.
    int midiFile = 0;
    Channels channels = Channels::stereo;
    // FL's "Extra data" (WAVRenderForm AcidBox / LoopMarkersBox / PlaylistMarkersBox, REA_rodada167l §3), WAV files
    // only: "Tempo information" (an acid chunk: tempo, beats, meter; off by default), "Loop markers" (a smpl chunk
    // with the song as one loop; on), "Playlist markers" (the Playlist's markers as cue points with their names; on)
    bool saveTempo = false;
    bool loopMarkers = true;
    bool playlistMarkers = true;
    // File › Export › "Master..." (Ctrl+Alt+M; round 168e: LYNX's own mastering where FL sends the render to FL Cloud):
    // the render is brought to `masterLufs` integrated under a −1 dBTP ceiling (core/Mastering.h). `master` is set by
    // that item only (not remembered); the target is remembered.
    bool master = false;
    double masterLufs = -14.0;
    // Round 190ap (LYNX's own, off by default): "One file per marker section" — the song is cut at its Playlist
    // markers and each section becomes a file named after its marker ("<name> - 02 Verse"); with stems, each section
    // gets its stems. Song range only (markerSections).
    bool sections = false;
    // Round 190ol (LYNX's own, off by default): "One file per section" — the same, cut at the Sections lane's sections
    // (core/Sections.h) instead of the markers; each file is named after its section. Wins over `sections` when both are on.
    bool songSections = false;
    // Issue #579 (round 193c): also the project's video with this mix as its sound (core/VideoExport.h). Before, a switch that
    // was remembered until LYNX closed. Saved ("withVideo") only when it is on.
    bool withVideo = false;
    // Issue #215 (round 190ng): the file name's template with wildcards (core/ExportNaming.h; "$project" = as before)
    std::string nameTemplate = "$project";
    // Issue #483 (round 191m; not saved, set by the Export window as it starts a render): with several formats, what in
    // the main file's name becomes what in another format's (the wildcards that depend on the format, $bitdepth /
    // $bitdepthunit / $format, filled for that format: exportnaming::formatRename), by Format. Empty: the same name, as
    // before.
    std::vector<std::pair<std::string, std::string>> formatRenames;

    bool operator== (const Options&) const = default;
};

// Choices offered by the window.
const std::vector<int>& mp3Bitrates();  // kbps
const std::vector<int>& oggBitrates();  // kbps (JUCE's Vorbis encoder's settings)
const std::vector<int>& aacBitrates();  // kbps (Media Foundation's AAC encoder: 96, 128, 160, 192)
// Round 190yw (G-audioExport:3.0): 22050, 32000, 44100, 48000, 88200, 96000, 176400, 192000 Hz (22.05 / 32 / 176.4 added);
// round 192f (discussion #577): + 352800 and 384000, for the lossless formats (carriesRate)
const std::vector<double>& sampleRates();
// Round 192f: whether a file of `format` can have this rate: above 192 kHz WAV, FLAC and AIFF, never MP3, Ogg or M4A
bool carriesRate (Format format, double rate) noexcept;
// ... every format `o` writes; and the rate its files get: `rate`, or half of it (384 → 192, 352.8 → 176.4 kHz) when one
// of them can't have it
bool carriesRate (const Options& o, double rate);
double rateFor (const Options& o, double rate);
// Round 190yw: the average bitrate (kbps) LAME's VBR quality `q` (0..9) gives a typical mix (LAME's own -V table:
// 245, 225, 190, 175, 165, 130, 115, 100, 85, 65) — the window's size estimate; −1 / out of range: 0
int mp3VbrKbps (int q) noexcept;

// ".wav", ".mp3", ".ogg", ".flac", ".aif", ".m4a"
const char* extension (Format format);
// The name the window shows: "WAV", "MP3", "OGG", "FLAC", "AIFF", "M4A" (FL's name for its AAC box)
const char* formatName (Format format);

// Every format the export writes, `format` first, then the others of `moreFormats` in WAV, MP3, OGG, FLAC, AIFF, M4A
// order.
std::vector<Format> formatsOf (const Options& o);

// FL's "LastExportedFormats" (REA round 139, FLEngine FUN_011dd840 / the render window's close): a mask of the ticked
// format boxes, bit 3 WAV, 4 MP3, 5 OGG, 6 FLAC, 7 MIDI, 9 M4A; 8 (WAV) when nothing valid was saved (< 8 or > 0x3FF).
// The File › Export entries open the window with one format (WAV 3, MP3 4, OGG 5, FLAC 6, MIDI 7, M4A 9) or, with
// "Last exported format(s)", the boxes of that mask.
// AIFF has no box in FL (0: it is left out of the mask).
constexpr std::uint32_t flFormatBit (Format f) noexcept
{
    return f == Format::wav ? 0x8u : f == Format::mp3 ? 0x10u : f == Format::ogg ? 0x20u : f == Format::flac ? 0x40u : f == Format::aac ? 0x200u : 0u;
}
constexpr std::uint32_t flMidiBit = 0x80u; // (round 190zz-b: FL's MID box; Options::midiFile)
std::uint32_t flLastExportedMask (const Options& o) noexcept; // the mask of the formats `o` writes
Options withFlLastExported (Options o, std::uint32_t mask);    // `o` with the formats of an FL mask (invalid → WAV)
Options withSingleFormat (Options o, Format f);                // what an FL File › Export › "<format> file..." entry opens
Options withMidiOnly (Options o);                              // FL's File › Export › "MIDI file...": MID alone (round 190zz-b)
// The main file's extension: ".mid" for MID alone (midiFile 1), else extension (format) (round 190zz-b).
const char* fileExtension (const Options& o);

// Bits per sample written to the file (32 = float WAV; MP3/OGG/M4A encode from floats or 16 bits and report 16).
int fileBits (const Options& o) noexcept;

// Whether dither is applied: integer output of 16 or 24 bits (WAV, FLAC, AIFF) with dither on (MP3/OGG/M4A/float never).
bool usesDither (const Options& o) noexcept;

// MP3 is limited to MPEG-1 rates: higher project rates are encoded at 48 kHz (44.1 kHz family → 44.1 kHz).
double mp3SampleRate (double rate) noexcept;

// M4A (AAC): the platform encoders take 44.1 or 48 kHz. The render is brought there by halving its rate (88.2 → 44.1,
// 96 / 192 → 48, 176.4 → 44.1): aacSampleRate is the file's rate (0 = a rate that is not 44.1 / 48 kHz times a power of
// two, which M4A cannot take), aacDecimation the factor (1, 2 or 4...; 0 = not possible).
double aacSampleRate (double rate) noexcept;
int aacDecimation (double rate) noexcept;
// Lowers the rate of `x` (sampled at `rate`) by `factor` (a power of two), in halving stages: each a linear-phase
// Kaiser-windowed sinc low-pass (≥ 90 dB stop band, flat to 20 kHz) taking every second sample, aligned so the output
// keeps the input's timing (no delay; output length ceil (n / factor) per stage). factor 1 = unchanged.
std::vector<float> decimate (const std::vector<float>& x, double rate, int factor);

// What the render window shows before the export (FL: "Length: 144 bars  Total time: 3'57''  Disk space: 38.76 MB"):
// the music's length in bars and the file size the options give for `seconds` (one file; the tail not counted;
// FLAC and the lossy formats are estimates).
double lengthInBars (double seconds, double bpm, Meter meter) noexcept;
std::int64_t estimatedBytes (const Options& o, double seconds) noexcept;

// The notes FL's File › Export › "MIDI file..." writes (REA round 139): in song mode, each pattern clip's part of its
// pattern placed at the clip (notes from `offset` to `offset + length`, cut at the clip's end; muted clips / notes /
// playlist tracks left out; with Song::patternClipTakeover, none from where a later clip of the same pattern starts —
// issue #158, as playback), sorted; in pattern mode or with no pattern clip, the current pattern's notes.
std::vector<Note> midiExportNotes (const Song& song);

// Round 190yh (audit G-midiExport: "automation, note slides / pan / fine pitch and channel volume / pan left out of the
// .mid with an empty report"): what the MIDI file export leaves out of `song`, as the other exports list it: an English
// text with a {0} for the count, and the count. Empty when the file holds everything that plays.
struct MidiExportLoss
{
    std::string text;
    int count = 0;
};
std::vector<MidiExportLoss> midiExportLosses (const Song& song);

// Round 190yw (audit G-midiExport f96c3d: "no CC / pitch-bend export of automation"): the controller events File › Export ›
// MIDI file writes beside each channel's notes. Channel volume / pan as CC 7 / 10 on FL's MIDI import law turned round
// (FL's import sets the channel's 0…12800 to CC × 100, REA_rodada167i §1.6, so CC = round (value × 128), at most 127): the
// channel's own level at tick 0 when it is not FL's default (or when it is automated), then its automation clips (song
// mode, sampled every 1/32 note, a change written when the CC value changes) and its pattern events. A channel's MIDI
// controller parameters (core/MidiControls.h: CC n, the pitch bend of a MIDI channel) go out as that CC / pitch bend.
// `midiChannel` 1…16, or 0 = the MIDI channels the channel's notes use (their colours). Keyed by LYNX channel; each list
// sorted by tick. `patternIndex` < 0: what saveSong writes (the arrangement in song mode, else the current pattern).
struct MidiControllerEvent
{
    std::int64_t tick = 0;
    int cc = 0;          // 0…127, or −1 = pitch bend
    int value = 0;       // 0…127 (pitch bend 0…16383)
    int midiChannel = 0; // 1…16, 0 = the notes' channels
    bool operator== (const MidiControllerEvent&) const = default;
};
std::map<int, std::vector<MidiControllerEvent>> midiExportControllers (const Song& song, int patternIndex = -1);
// Whether the MIDI export writes automation of `t` (channel volume / pan, a channel's MIDI CC or pitch bend parameter).
bool midiExportWrites (const AutomationTarget& t) noexcept;

// Remembered between sessions as "key=value" lines; unknown or bad values fall back to the defaults (clamped).
std::string toText (const Options& o);
Options fromText (const std::string& text);
Options clamped (Options o);
// Issue #508 (round 190yr): the frames of silence written before the music (Options::leadSeconds at this rate; 0 = none)
std::int64_t leadFrames (const Options& o, double sampleRate) noexcept;

// --- the song that is rendered ------------------------------------------------------------------------------------

// Copy of `song` ready to render (always song mode, no loop region), with the range repeated `loops` times and, when
// `tailTicks` > 0, an empty tail after it. `musicTicks` receives the length of the music (all the loops, no tail);
// `loopTicks` one pass. Selection = song.loopStart..loopEnd (falls back to the whole song when there is none).
// Clips crossing the selection's edges are cut there (audio and pattern offsets follow).
Song makeRenderSong (const Song& song, const Options& o, std::int64_t tailTicks, std::int64_t& musicTicks, std::int64_t& loopTicks);

// The selection exists (loop region set and inside the song).
bool hasSelection (const Song& song) noexcept;
// Round 190pr: the spans [from, to) of the song an export of it plays, in order. Song::exportMarkers on (FL 2026's
// render): from the first Start marker (else bar 1) to the song's end, over every Marker skip's section; Marker pauses
// and marker loops are not followed. Off: the whole song, { 0, end }
std::vector<std::pair<std::int64_t, std::int64_t>> exportSpans (const Song& song);
// (round 190sv) the spans of FL's actions alone, before exportSpans cuts them to the LYNX =START / =END markers (issue #304)
std::vector<std::pair<std::int64_t, std::int64_t>> exportSpansFlActions (const Song& song);

// Inserts that get sound: a channel goes to them or another insert sends to them (Master excluded). Round 190gh (B7):
// also the inserts fed only by extra outputs — a hosted multi-output instrument's Connections (as the engine plays
// them, "Process inactive inputs and outputs" included), FPC pads with their own mixer offset, a generator Patcher's
// "To LYNX" outputs, and an effect slot's sends (Fruity Send, Transmitter, a hosted effect's Connections).
std::vector<int> stemTracks (const Song& song);
// FL's Mixer › Disk recording › "Render armed / selected tracks to wave file(s)" (REA round 165f-mixer): the inserts
// of `only` (each once, in mixer order, the Master excluded) whether or not they get sound; empty = stemTracks (song).
std::vector<int> stemTracks (const Song& song, const std::vector<int>& only);

// Channels that play something in the range: notes in a pattern placed in the Playlist (or the current pattern in
// pattern range), or an audio clip.
std::vector<int> stemChannels (const Song& song, Range range);

// Copy of the song where only `channel` plays (every other channel muted); the mixer stays as it is. `dry` (Stems::
// channelsDry): the channel's insert loses its sends and goes to the Master at its route level, so what the buses
// and the send effects add is left out (a channel on the Master itself is unchanged).
Song makeChannelStemSong (const Song& song, int channel, bool dry = false);

// "<base> - <number> <name><ext>" with characters that are illegal in file names replaced.
std::string stemFileName (const std::string& base, int number, const std::string& name, const char* ext);

// --- "Split mixer tracks" in one render (round 190gj, P9) -----------------------------------------------------------
// FL renders the split mixer tracks in one pass (TRENDERFORM, REA_rodada84 §1). LYNX's stem of an insert is the render
// of makeBounceSong (song, insert): that insert alone (soloed with its sources), straight to a neutral Master. The same
// samples come out of one render of the whole song when that render's insert outputs are tapped: the stem render's
// Master adds up its own channels and the routes that carry sound into it — the insert, and whatever feeds it that
// also goes to the Master — each delayed by that render's delay compensation, and its neutral Master passes the sum
// as it is. planStemTap says how (or why not: then the stem is rendered alone, as before).
struct StemTap
{
    bool ok = false;
    std::string why; // when not ok: what the stem's own render does differently
    struct Input
    {
        int track = 0;      // an insert whose output is tapped
        float level = 1.0f; // its route level into the Master (the stem render's)
        int delay = 0;      // the stem render's delay on that route (samples)
    };
    std::vector<Input> inputs; // in the order the stem render's Master adds them (after its own channels)
    int latency = 0;           // the stem render's delay compensation total (its export trims that much)
};

// The stem of insert `track` from a render of `shared` (the song that render plays: solos cleared), whose instruments
// and effects report these latencies (the layout of computePdc; an engine's after its plugin warm-up).
StemTap planStemTap (const Song& shared, int track, const std::vector<int>& channelLatency,
                     const std::vector<std::vector<int>>& slotLatency, double sampleRate);

// What a stem render's Master adds up, made from the taps of the shared render, one block after another (the blocks in
// order, the same sizes as that render's): its own channels' sum (`masterL/R`, the shared render's Master input before
// its routes; nullptr = silence) then each input of the plan through its delay line, exactly as the stem render's Master
// (RackRenderer::pullInputs) does.
class StemMixer
{
public:
    explicit StemMixer (const StemTap& plan);
    StemMixer (StemMixer&&) noexcept;
    ~StemMixer();
    // `tapLeft / tapRight (input index)`: that input's tap for this block (n samples)
    void mix (const float* masterL, const float* masterR, const float* const* tapLeft, const float* const* tapRight, float* outL,
              float* outR, int n) noexcept;

private:
    StemTap plan;
    std::vector<std::unique_ptr<DelayLine>> lines; // per input (nullptr = no delay)
};

// --- one file per marker section (round 190ap) ----------------------------------------------------------------------
// A stretch of the song between two Playlist markers.
struct Section
{
    std::string name;            // the marker's name ("Start" before the first marker; "Marker 3" for a nameless one)
    std::int64_t start = 0, end = 0; // ticks
    bool exported = true;        // round 193c (#404): its tick in the Export window's list
    bool operator== (const Section&) const = default;
};

// The song's sections: the plain Playlist markers (not the actions, not the time signatures: the same ones that become
// cue points) cut the arrangement from its start to its end. What lies before the first marker is the section "Start";
// markers at the same place count once; an empty stretch and markers at or after the song's end give no section.
// No marker: empty (there is nothing to split by).
std::vector<Section> markerSections (const Song& song);

// The song with `section` as its time selection, to be rendered with Range::selection (so the clips that cross its
// edges are cut there, as for any selection).
Song makeSectionSong (const Song& song, const Section& section);
// `o` as each section is rendered with: the selection range, once (a section is not looped).
Options sectionOptions (Options o);
// Whether an export with `o` is split by sections: the option is on, the range is the song and it has markers (ticked or not).
bool exportsSections (const Song& song, const Options& o);
// Round 190ol: the Sections lane's sections as export sections (in song order; a gap between two is not exported)
std::vector<Section> laneSections (const Song& song);
// The sections an export with `o` cuts the song into: the lane's with "One file per section", else the markers' (empty: one
// file)
std::vector<Section> allSections (const Song& song, const Options& o);
// Those of them whose tick is on: the ones an export writes (round 193c, discussion #404)
std::vector<Section> exportSections (const Song& song, const Options& o);
// Sets the ticks of allSections (song, o), in its order, in the song's markers or sections
void tickSections (Song& song, const Options& o, const std::vector<bool>& on);
// Each section's file name without extension, in the order of `sections` (all of them, so a name doesn't change with the
// ticks). `base` with "$section" (core/ExportNaming.h): that filled with the section's name, a second section of the same name
// as "Rain 2"; else sectionBaseName with the section's place. "$track" stays for the stems.
std::vector<std::string> sectionFileNames (const std::string& base, const std::vector<Section>& sections);

// "<base> - <NN> <name>" (no extension: the stems of a section add theirs): the number is the section's place, two
// digits (three from 100 sections on) so the files sort in song order; illegal file name characters replaced.
std::string sectionBaseName (const std::string& base, int number, int count, const std::string& name);

// Round 190vt (QW-F10, FL 26.1.6 #22573): "Split mixer tracks" › Current — true when the export writes the Current track's
// stem (asked, mixer-track stems, and the song has FL's Current track). Its song: the Current track's source alone
// (`source`, the Mixer's selected track; the Master — the full mix — for 0, −1 or the Current track itself) with the Current
// track's effects after its own (as many as fit in the slots); the Current track's EQ is not applied.
bool includesCurrentStem (const Song& song, const Options& o);
Song currentStemSong (const Song& song, int source);

// How many files an export writes with `o`: one per format, times the stems (and the full mix), times the sections.
int fileCount (const Song& song, const Options& o, const std::vector<int>& onlyTracks = {});

// --- export presets (round 190ap) -------------------------------------------------------------------------------------
// The window's choices under a name ("Stems for mixing", "MP3 demo"), kept between sessions.
struct Preset
{
    std::string name;
    Options options;
    bool operator== (const Preset&) const = default;
};
// A preset's name as it is kept: one line, no brackets at the ends, trimmed, at most 60 characters ("" = not a name).
std::string cleanPresetName (const std::string& name);
// The presets' file: "[name]" then the options' "key=value" lines, one block per preset, in the list's order.
std::string presetsToText (const std::vector<Preset>& presets);
std::vector<Preset> presetsFromText (const std::string& text);
// `presets` with `preset` added, or replacing the one of the same name (compared without case); the list stays sorted
// by name.
std::vector<Preset> withPreset (std::vector<Preset> presets, Preset preset);
std::vector<Preset> withoutPreset (std::vector<Preset> presets, const std::string& name);
// Issue #355 (round 190td): the preset named `from` named `to` (cleaned) with its choices; another preset already named
// `to` is replaced, as Save as replaces it. Unchanged when `from` is not there or `to` is no name.
std::vector<Preset> withPresetRenamed (std::vector<Preset> presets, const std::string& from, const std::string& to);

// "Same as last time": what the last export was made with and where it went (the full path of the file chosen then,
// extension included). `file` empty = nothing was exported yet.
struct LastExport
{
    Options options;
    std::string file;
    bool operator== (const LastExport&) const = default;
};
std::string lastExportToText (const LastExport& last);
LastExport lastExportFromText (const std::string& text);
// The file the same export writes for a project named `projectName` now: the last folder, the project's name, the
// last format's extension ("" when there is no last export or no name).
std::string sameAsLastFile (const LastExport& last, const std::string& projectName);

// --- post-processing of the rendered audio --------------------------------------------------------------------------

// Tail handling on the whole render (`frames` per channel): cut drops what follows `loopFrames`; wrap adds it back
// from the start (wrapping more than once if the tail is longer than the loop) and then cuts; leave does nothing.
void applyTail (std::vector<float>& left, std::vector<float>& right, std::int64_t loopFrames, TailMode mode);

// Gain that brings `peak` to full scale (1 when silent).
float normalizeGain (float peak) noexcept;

// Mono choices: the result goes to `left` (right is left untouched for stereo).
void toChannels (float* left, const float* right, int n, Channels mode) noexcept;
inline int channelCount (Channels mode) noexcept
{
    return mode == Channels::stereo || mode == Channels::hardwareOutputs || mode == Channels::masterChannels ? 2 : 1;
}

// "m:ss" (or "h:mm:ss") for the total time line.
std::string formatDuration (double seconds);

// --- FL's extra data in exported WAV files (REA_rodada167l §3) -----------------------------------------------------

struct WavExtras
{
    bool loop = false;              // smpl: one loop over the music
    std::int64_t musicFrames = 0;   // the music's length (no tail): the loop is [0, musicFrames − 1]
    std::int64_t leadFrames = 0;    // issue #508: the silence before the music (the loop and the markers start after it)
    bool acid = false;              // acid: tempo information
    float tempo = 120.0f;
    int numerator = 4, denominator = 4;
    struct Cue
    {
        std::int64_t frame = 0;
        std::string name;           // empty: FL's "Marker <index>"
    };
    std::vector<Cue> markers;       // cue + LIST adtl labl + tlst
    // Round 190yw (audit G-audioExport:6.0 "no WAV metadata", owner option a): a RIFF LIST/INFO chunk with the song's
    // Project info — INAM title, IART artist, ICMT comments, ISFT the program ("LYNX SHARE <version>"), each UTF-8, ending
    // in a 0 and padded to an even size. Written only when title, artist or comment is set (ISFT alone never), so a song
    // without them exports the same bytes as before. LYNX's own; FL writes no INFO chunk.
    struct Info
    {
        std::string title, artist, comment, software;
        bool any() const noexcept { return ! title.empty() || ! artist.empty() || ! comment.empty(); }
    };
    Info info;
};

// What `o` asks for, for the export of `song` (the range the export plays: the selection's markers move to its start)
// at `sampleRate`. Plain Playlist markers only (the actions and the time signatures are not cue points).
WavExtras wavExtras (const Song& song, const Options& o, double sampleRate);

// The chunks FL writes after "data", in its order: smpl, acid, cue , LIST adtl (labl), tlst, then (round 190yw) LYNX's
// LIST INFO when `x.info` has a title, artist or comment. Empty when nothing is on.
// `dataFrames` = the frames in the file (the acid's beat count). Byte layout from FL 2026's renders (§3).
std::vector<std::uint8_t> wavExtraChunks (const WavExtras& x, double sampleRate, std::int64_t dataFrames);

// Appends `chunks` to the RIFF/WAVE file at `path` and fixes the RIFF size (a "data" chunk of odd size gets its pad
// byte first). False if the file is not a RIFF/WAVE file or cannot be written.
bool appendWavChunks (const std::string& path, const std::vector<std::uint8_t>& chunks);
// The frames in the "data" chunk of the WAV file at `path` (fmt's block align), −1 if it is not one.
std::int64_t wavDataFrames (const std::string& path);
// What the export does after writing a WAV file: the chunks of `x` appended (nothing to do = true).
bool appendWavExtras (const std::string& path, const WavExtras& x, double sampleRate);
// Round 190yw: the LIST/INFO chunk of `info` (header included), empty when it has no title, artist or comment.
std::vector<std::uint8_t> wavInfoChunk (const WavExtras::Info& info);
} // namespace lynx::exportopts
