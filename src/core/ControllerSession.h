#pragma once

// The MIDI controller layer (round 190aw, phase A of REA_rodada190as §3.3): what a controller profile
// (core/ControllerProfile.h) drives, and the code that runs a profile against it.
//
//   device bytes ─► Hub::input ─► Session ─► Surface (transport, mixer bank, Channel Rack, plugin page, pads)
//   device bytes ◄─ Hub::refresh ◄─ Session ◄─ Surface (LEDs, motor faders, display text; only what changed)
//
// The Surface is LYNX seen from a controller; the app implements it (ui/ControllerBridge), tests use a fake one. The
// later phases (the local control API of issue #75, FL-style device scripts) sit on the same Surface.
//
// Links made by hand come first: a controller the user linked with "Link to MIDI controller" is not taken by the
// profile (Surface::linkedByHand), and a device without a profile ("Generic controller") is not touched at all.
// No JUCE.

#include <array>
#include <atomic>
#include <bitset>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/ControllerProfile.h"
#include "core/Preferences.h"

namespace lynx::controller
{
enum class Param : std::uint8_t { volume, pan };
enum class Switch : std::uint8_t { mute, solo, arm };

// LYNX as a controller sees it. Values are 0…1 as automation and MIDI links use them (a pan's centre is 0.5).
// Mixer track 0 is the Master, 1… are the inserts. Message thread only.
class Surface
{
public:
    virtual ~Surface() = default;

    // transport and other buttons
    virtual void command (Command c) = 0;
    virtual bool lit (Command c) const = 0; // play: playing, stop: stopped, record, loop: pattern mode, metronome
    virtual void jog (int steps) = 0;       // the song position, in beats
    virtual bool busy() const = 0;          // playing, counting in or waiting for the first note: there is something to stop
    virtual void locate (double seconds) = 0; // the song position, in seconds from the start

    // mixer
    virtual int mixerTracks() const = 0;
    virtual int selectedMixerTrack() const = 0;
    virtual void selectMixerTrack (int track) = 0;
    virtual std::string mixerName (int track) const = 0;
    virtual float mixerValue (int track, Param p) const = 0;
    virtual void setMixerValue (int track, Param p, float value) = 0;
    virtual bool mixerSwitch (int track, Switch s) const = 0;
    virtual void setMixerSwitch (int track, Switch s, bool on) = 0;

    // Channel Rack
    virtual int channels() const = 0;
    virtual int selectedChannel() const = 0;
    virtual void selectChannel (int channel) = 0;
    virtual std::string channelName (int channel) const = 0;
    virtual float channelValue (int channel, Param p) const = 0;
    virtual void setChannelValue (int channel, Param p, float value) = 0;
    virtual bool channelMuted (int channel) const = 0;
    virtual void setChannelMuted (int channel, bool muted) = 0;

    // the focused plugin (the selected channel's instrument) and its parameters
    virtual std::string pluginName() const = 0;
    virtual int pluginParams() const = 0;
    virtual std::string pluginParamName (int index) const = 0;
    virtual float pluginParam (int index) const = 0;
    virtual void setPluginParam (int index, float value) = 0;

    // pads: notes into the selected channels, and the selected channel's steps in the current pattern
    virtual void playNote (int key, float velocity, bool on) = 0;
    virtual int steps() const = 0;
    virtual bool step (int index) const = 0;
    virtual void setStep (int index, bool on) = 0;

    // the clip grid (round 193a): its tracks and scenes from 0. A press does what a click on the slot's button does (plays the
    // clip; an armed track's empty slot records; an empty slot stops the track), and is followed by its release.
    virtual int clipTracks() const = 0;
    virtual int clipScenes() const = 0;
    virtual ClipState clipState (int track, int scene) const = 0;
    virtual bool clipTrackPlays (int track) const = 0;
    virtual void launchClip (int track, int scene, bool pressed) = 0;
    virtual void stopClipTrack (int track) = 0;
    virtual void launchScene (int scene) = 0;

    // a controller the user linked by hand (project or global link): the profile leaves it alone
    virtual bool linkedByHand (int cc, int channel) const = 0;
    // the same for a button's or pad's note
    virtual bool noteLinkedByHand (int /*note*/, int /*channel*/) const { return false; }

    // For devices whose pads have a logic of their own (round 193a, core/FirePads.h; issue #380). The defaults: LYNX has none of it.
    // Said before the calls below, once per message and per refresh: what was looked up earlier may be old.
    virtual void lookAgain() const {}
    // Another project or another pattern on the screen: what a held pad began does not end there.
    virtual std::uint64_t place() const { return 0; }
    // A channel's row in the current pattern, as the Channel Rack shows it, seen through a window of 16 steps.
    struct PadRow
    {
        // `notes`: the row holds notes that are no steps (the rack shows a small Piano roll picture). A click there never changes
        // a note, and neither does a pad.
        enum class Kind : std::uint8_t { none, steps, notes } kind = Kind::none;
        int steps = 0;       // the row's steps in the pattern
        bool grows = false;  // the pattern's length is automatic: a step after its end makes it longer (a set length stays)
        int loop = 0;        // the row repeats from this step on (0: it does not)
        int playing = -1;    // the step that sounds now
        std::uint32_t colour = 0xFF808080u; // 0xFFRRGGBB
        std::array<bool, 16> on {}; // a step, or a note that starts there
    };
    virtual PadRow padRow (int /*channel*/, int /*firstStep*/) const { return {}; }
    virtual void setPadStep (int /*channel*/, int /*step*/, bool /*on*/) {}
    enum class StepValue : std::uint8_t { velocity, pan, modX, modY };
    virtual void turnStep (int /*channel*/, int /*step*/, StepValue, float /*change*/) {} // (change: of the value's whole range)
    // The row repeats from this step on (0: it does not), and its repeats written out as notes.
    virtual void loopRow (int /*channel*/, int /*steps*/) {}
    virtual void burnLoop (int /*channel*/) {}
    virtual void soloChannel (int /*channel*/) {}
    virtual void routeChannel (int /*channel*/, int /*change*/) {} // to the mixer track `change` further on
    // Mod X / Mod Y of a channel (its filter), the low and the high band of a mixer track: 0…1
    enum class Tone : std::uint8_t { modX, modY, low, high };
    virtual float tone (Tone, int /*channel or track*/) const { return 0.5f; }
    virtual void setTone (Tone, int /*channel or track*/, float) {}
    virtual int drumNote (int /*pad*/) const { return -1; } // of the selected channel; −1: that pad has nothing
    virtual void playChannel (int /*channel*/, float /*velocity*/, bool /*on*/) {}
    enum class Extra : std::uint8_t { waitForInput, countIn, loopRecord, snap, browser, previousWindow, nextWindow };
    virtual void extra (Extra) {}
    virtual bool extraOn (Extra) const { return false; }
    // What plays clips on the screen now: the clip grid (the Clip-launch layout), the Playlist in Performance mode, or nothing
    // (then `sayNoClips` puts the reason into the hint line; the layout is the user's and stays).
    enum class Clips : std::uint8_t { none, grid, playlist };
    virtual Clips clips() const { return Clips::none; }
    virtual void sayNoClips() {}
    virtual int listTracks() const { return 0; }
    virtual int listClips (int /*track*/) const { return 0; } // the track's clips before the Start marker, in their order
    virtual ClipState listClip (int /*track*/, int /*column*/) const { return ClipState::empty; }
    virtual void playListClip (int /*track*/, int /*column*/, bool /*pressed*/, bool /*wholeColumn*/) {}
    virtual void stopListTrack (int /*track*/) {}

    // around the messages of one timer tick (the app applies the values set in between as one edit)
    virtual void beginBatch() {}
    virtual void endBatch() {}
};

// What the devices of one group share (a Mackie Control and its extenders move as one bank).
struct Shared
{
    int mixerBank = 0;   // strip 0 of the first unit is insert 1 + mixerBank
    int channelBank = 0;
    int page = 0;        // the plugin parameter page
    int layer = 0;
    int strips = 8;      // all units together
    int clipTrack = 0, clipScene = 0; // the clip grid's bank (round 193a)
    int sceneRows = 1;
    int pads = 0;        // what the pads do (Profile::pads)
    bool shift = false;  // held

    // the same controls behind the device's knobs, faders and pads?
    bool sameTargets (const Shared& o) const noexcept
    {
        return mixerBank == o.mixerBank && channelBank == o.channelBank && page == o.page && layer == o.layer;
    }
};

// The messages a profile takes, for a quick test on the MIDI thread (every layer's lines).
struct Claims
{
    std::array<std::bitset<128>, 16> notes {}, ccs {};
    std::bitset<16> bend {};

    explicit Claims (const Profile& profile);
    Claims() = default;
    // A short message (status + data). Notes off count as their note. False for anything else.
    bool has (const std::uint8_t* bytes, std::size_t size) const noexcept;
    // The same, leaving out the controllers linked by hand: `linkedCcs` has a bit per CC number (0…63, 64…127) that a
    // project or global MIDI link uses.
    bool takes (const std::uint8_t* bytes, std::size_t size, std::uint64_t linkedLow, std::uint64_t linkedHigh) const noexcept;
};

using Send = std::function<void (const std::uint8_t* bytes, std::size_t size)>;

// One device running one profile.
// Pads that play notes sound at once: they do not wait for the window's timer (30 times a second; round 193a). The message thread says
// what each of the device's notes plays, the MIDI thread plays it and remembers it until the pad comes up. The audio thread has no
// part in this: it gets the notes as those of any keyboard.
class PadKeys
{
public:
    static constexpr int none = -1, channel = 256; // 0…127: that key on the selected channels; channel + n: Channel Rack row n
    explicit PadKeys (int fixedVelocity = 0) noexcept : velocity ((std::int16_t) fixedVelocity)
    {
        for (std::size_t i = 0; i < places; ++i)
            play[i].store (none), sounding[i] = none;
    }

    // message thread
    void set (int midiChannel, int note, int what) noexcept { play[place (midiChannel, note)].store ((std::int16_t) what, std::memory_order_relaxed); }
    void setVelocity (int fixed) noexcept { velocity.store ((std::int16_t) fixed, std::memory_order_relaxed); } // 1…127; 0: the pad's own
    void open() noexcept { const Guard g (busy); closed = false; }
    // The device goes: nothing starts any more, and what sounds is handed to `end` (what).
    template <typename End> void close (End&& end)
    {
        for (std::size_t i = 0; i < places; ++i)
        {
            auto was = none;
            {
                const Guard g (busy);
                closed = true;
                was = std::exchange (sounding[i], none);
            }
            if (was != none)
                end (was);
        }
    }

    // MIDI thread, for a note message of the device: what ends and what starts now (none: nothing).
    struct Now { int ends = none, starts = none, velocity = 0; };
    Now message (int midiChannel, int note, int value) noexcept
    {
        const auto i = place (midiChannel, note);
        const Guard g (busy);
        Now now;
        now.ends = std::exchange (sounding[i], none);
        if (value > 0 && ! closed && (now.starts = play[i].load (std::memory_order_relaxed)) != none)
        {
            const auto fixed = velocity.load (std::memory_order_relaxed);
            now.velocity = fixed > 0 ? fixed : value;
            sounding[i] = now.starts;
        }
        return now;
    }

private:
    struct Guard // (held for a few instructions; between the MIDI and the message thread only)
    {
        explicit Guard (std::atomic_flag& f) noexcept : flag (f) { while (flag.test_and_set (std::memory_order_acquire)) {} }
        ~Guard() { flag.clear (std::memory_order_release); }
        std::atomic_flag& flag;
    };
    static constexpr std::size_t places = 16 * 128;
    static std::size_t place (int midiChannel, int note) noexcept { return (std::size_t) ((midiChannel & 15) << 7 | (note & 127)); }
    std::array<std::atomic<std::int16_t>, places> play;
    std::atomic<std::int16_t> velocity;
    std::atomic_flag busy = ATOMIC_FLAG_INIT;
    std::array<int, places> sounding; // (under busy)
    bool closed = false;              // (under busy)
};

// A device whose pads and buttons have a logic of their own (the profile's "pads-by" line, core/FirePads.h): its messages come here
// instead of to the profile's lines. Message thread only.
class Pads
{
public:
    virtual ~Pads() = default;
    virtual void begin() = 0; // the device shows nothing LYNX knows of: everything is sent again
    // `played`: the MIDI thread has played this pad already (PadKeys)
    virtual void input (const std::uint8_t* bytes, std::size_t size, Surface& surface, bool played) = 0;
    virtual std::shared_ptr<PadKeys> keys() const { return nullptr; }
    virtual void refresh (const Surface& surface, const Send& send, bool busy, double nowMs) = 0;
    virtual void letGo (Surface& surface) = 0; // what is held down ends
    virtual void close (const Send& send) = 0; // lights out
};

class Session
{
public:
    ~Session();
    Session (std::shared_ptr<const Profile> profile, int unitOffset);

    const Profile& profile() const noexcept { return *prof; }
    int unitOffset() const noexcept { return offset; }

    // The device opened: the profile's init messages, then everything the device shows.
    void open (const Surface& surface, const Shared& shared, const Send& send);
    // The device closes: LEDs off, display cleared, the profile's exit messages.
    void close (const Send& send);

    // A message from the device. Returns false when the profile has nothing for it (it then plays as before).
    // `played`: the MIDI thread has played this pad already (padKeys).
    bool input (const std::uint8_t* bytes, std::size_t size, Surface& surface, Shared& shared, bool played = false);
    // What its pads play, for the MIDI thread (null: none of them plays a note).
    std::shared_ptr<PadKeys> padKeys() const { return keys; }
    // Sends what changed since the last call.
    // `busy`: the device has not taken the last messages yet (a grid of colours waits then and sends its newest state).
    void refresh (const Surface& surface, const Shared& shared, const Send& send, bool busy = false);
    // The device's answer to the Universal Device Inquiry (the whole message F0 7E ... F7). Returns false for another message.
    bool identityReply (const std::uint8_t* bytes, std::size_t size, const Surface& surface, const Shared& shared, const Send& send);
    // The device goes: what it holds down (notes, a clip, Shift) is let go.
    void releaseHeld (Surface& surface, Shared& shared);
    // The device was pulled out and put back: what it held is let go, and all it shows is sent once more.
    void deviceBack (Surface& surface, Shared& shared);
    // The bank, page or layer moved: absolute controls have to reach their new targets' values again.
    void targetsMoved() noexcept;

private:
    struct Target;
    struct Held { int key = -1, track = -1, scene = -1; }; // a pad's note, or its clip
    void begin (const Surface& surface, const Shared& shared, const Send& send);
    void publishKeys (const Shared& shared);
    static void letGo (const Held& h, Surface& surface);
    int mixerTrack (int strip, const Surface& surface, const Shared& shared) const noexcept;
    int channelIndex (int strip, const Surface& surface, const Shared& shared) const noexcept;
    int paramIndex (int strip, const Surface& surface, const Shared& shared) const noexcept;
    void apply (const Binding& b, int element, int value14, bool is14, Surface& surface, Shared& shared);
    int feedbackValue (const FeedbackLine& f, int element, const Surface& surface, const Shared& shared) const;
    std::string displayText (const DisplayRow& row, int cell, const Surface& surface, const Shared& shared) const;
    void sendValue (const FeedbackLine& f, int element, int value, const Send& send) const;
    void sendAgain() noexcept;
    bool shownByAnother (const FeedbackLine& f, int element, const Shared& shared) const noexcept;
    void invalidateMotor (Feedback what, int strip) noexcept;

    std::shared_ptr<const Profile> prof;
    std::unique_ptr<Pads> pads; // (null: the profile's lines are all there is)
    std::shared_ptr<PadKeys> keys;
    std::array<int, 3> keysFor { -1, -1, -1 }; // the layer, the pads' use and Shift that `keys` were last told for
    int offset = 0;
    std::vector<std::vector<prefs::PickupState>> pickups; // [binding][element]
    std::vector<std::vector<int>> sent;                   // [feedback line][element], −1 = nothing sent yet
    std::map<std::pair<int, int>, std::string> shown;     // (row, cell) -> the text on the display
    std::bitset<64> touched;                              // mixer strips whose fader is held
    bool masterTouched = false;
    bool opened = false; // (it gets lights and text)
    enum class Answer : std::uint8_t { none, waiting, right, wrong };
    Answer answer = Answer::none;
    int asked = 0, ticks = 0;
    std::map<int, Held> held; // (kind, channel, number) -> what the press began
};

// Every connected device with a profile.
class Hub
{
public:
    struct Device
    {
        std::string input;  // the input port's name (the session's key)
        std::shared_ptr<const Profile> profile;
        bool operator== (const Device&) const = default;
    };

    // The devices now (in the Settings list's order). Sessions of devices that stay are kept; units of one group take
    // their strips in this order. Devices without a profile are left out. `send` gets the closing messages of the
    // sessions that go and the opening ones of the new.
    using DeviceSend = std::function<void (const std::string& input, const std::uint8_t* bytes, std::size_t size)>;
    void configure (const std::vector<Device>& devices, Surface& surface, const DeviceSend& send);
    // (`surface` null: nothing to let go)
    void closeAll (const DeviceSend& send, Surface* surface = nullptr);
    void identityReply (const std::string& device, const std::uint8_t* bytes, std::size_t size, const Surface& surface, const DeviceSend& send);

    bool has (const std::string& input) const noexcept;
    const Session* session (const std::string& input) const noexcept;
    bool input (const std::string& device, const std::uint8_t* bytes, std::size_t size, Surface& surface, bool played = false);
    using DeviceBusy = std::function<bool (const std::string& input)>;
    void refresh (const Surface& surface, const DeviceSend& send, const DeviceBusy& busy = {});
    void deviceBack (const std::string& input, Surface& surface);
    const Shared* shared (const std::string& group) const noexcept;

private:
    struct Entry
    {
        std::string input, group;
        std::unique_ptr<Session> session;
    };
    std::vector<Entry> entries;
    std::map<std::string, Shared> groups; // (a device without a group: its own, keyed by the input name)
};

// MIDI Machine Control (round 193a, issue #497: transport buttons of keyboards that send neither notes nor controllers).
struct MmcCommand
{
    std::uint8_t code = 0;
    double seconds = 0.0; // Locate (44h)
};
constexpr int maxMmcCommands = 8;
// LYNX follows what is addressed to every device (127) and to device 0, its own number.
constexpr std::uint8_t mmcAll = 0x7F, mmcNumber = 0x00;
// The commands LYNX follows in F0 7F <device> 06 <command>... F7, in their order; 0 for any other message.
int mmcCommands (const std::uint8_t* bytes, std::size_t size, MmcCommand (&out)[maxMmcCommands]) noexcept;

// A keyboard may send Machine Control AND a note or controller for one press of one button; when that is mapped too, the press
// arrives twice and a Play switch would start and pause. What comes by the OTHER way within this time is that press again and
// does nothing, once per press; presses by the same way all count, however quick.
class PressGuard
{
public:
    static constexpr double window = 300.0; // milliseconds
    // `source`: 0 = a mapped note, controller or profile button; others: Machine Control, by its device
    // Whether this press acts. `wanted`: it would do something now (Play while playing by Machine Control does not); one that
    // does nothing is not remembered as a press.
    bool acts (Command c, int source, double nowMs, bool wanted = true);

private:
    struct Last
    {
        double at = -1.0e9;
        int source = 0, presses = 0;
        std::map<int, int> again; // by other ways: how many of the presses arrived once more
    };
    std::array<Last, (std::size_t) Command::count> last;
};
// Play never pauses, Record never switches off and Stop never goes on to the start (they are orders there, not switches: a device
// that repeats them, or answers LYNX's own clock with them, changes nothing). Record is a press of the Record button, no more.
void runMmc (const MmcCommand& command, Surface& surface, PressGuard& guard, int source, double nowMs);

// Display helpers (also used by tests): a value as a controller's small display shows it.
std::string volumeText (float value01);    // "80%"
std::string panText (float value01);       // "C", "L50", "R100"
// A text cut and padded to `width` plain ASCII characters (accented Latin letters lose their accent, others become '?').
std::string displayAscii (const std::string& utf8, int width);
} // namespace lynx::controller
