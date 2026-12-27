#pragma once

// The devices side of the MIDI controller layer (round 190aw; core/ControllerSession.h): which input devices run a
// controller profile, the quick test on the MIDI thread that takes a profile's messages out of the normal path, the
// queue to the message thread, and the output ports the feedback goes to.

#include <array>
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <juce_audio_devices/juce_audio_devices.h>

#include "core/ControllerOutbox.h"
#include "core/ControllerSession.h"
#include "core/LiveEventQueue.h"
#include "core/Preferences.h"

namespace lynx
{
class ControllerIo
{
public:
    ControllerIo();
    ~ControllerIo();

    // --- message thread ---
    // LYNX as the controllers see it (the main window's bridge); null closes every session.
    void setSurface (controller::Surface* surface);
    // The built-in profiles plus the user's folder (read again on each call).
    void loadProfiles (const juce::File& userFolder);
    const controller::Library& library() const noexcept { return profiles; }
    // The input devices now and their settings. `openOutputs`: open the ports for the feedback (the app; not tests).
    void configure (const prefs::MidiPrefs& prefs, const std::vector<std::string>& inputNames, bool openOutputs);
    // The MIDI device list changed (round 190gh, hot-plug): a feedback port whose device is no longer listed under its
    // identifier is closed and looked for again by name.
    void devicesChanged() { apply (false); }
    // The profile a device runs (null: a generic controller), and the output port its feedback goes to ("" = none).
    std::shared_ptr<const controller::Profile> profileOf (const std::string& input) const;
    std::string outputOf (const std::string& input) const;
    // Each timer tick: the queued messages into the sessions, then what changed back to the devices. `learning`:
    // a MIDI learn was waiting this tick, so controller moves made the link and are not also run by the profile.
    void pump (bool learning);
    // Settings > MIDI "Play, stop and record by Machine Control" (on; round 193a). Off, those messages go on as any SysEx.
    void setMachineControl (bool on) noexcept { machineControl.store (on); }
    // A button of LYNX is about to be pressed by a note, a controller or a profile: false when Machine Control pressed it just
    // now for the same press (controller::PressGuard), or when it is not `wanted`.
    bool firstPress (controller::Command c, bool wanted = true);

    // The system's output ports, by name and identifier, and how one is opened (tests put their own here).
    struct Opened
    {
        std::shared_ptr<void> device; // goes on the message thread, once the thread that sends is done with it
        controller::Outbox::Sink send; // null: another program holds it
    };
    std::function<std::vector<std::pair<std::string, std::string>>()> listOutputs;
    std::function<Opened (const std::string& id)> openOutput;
    // Instead of the output ports (tests, --snapshot).
    std::function<void (const std::string& input, const std::uint8_t* bytes, std::size_t size)> onSend;

    // --- MIDI thread ---
    // MIDI Machine Control (round 193a: play, stop, record, rewind, forward, pause) is taken from every device, with a profile
    // or without, and so is a profile device's answer to the Device Inquiry.
    // True when the device's profile takes the message (it is queued for the message thread and must not play).
    // `linkedCcs`: the controllers linked by hand (bit per CC number), which the profile never takes.
    // `pad`: what a pad of the device plays right now, for the caller to play (controller::PadKeys).
    bool take (const std::string& device, const std::uint8_t* bytes, int size, const std::array<std::atomic<std::uint64_t>, 2>& linkedCcs,
               controller::PadKeys::Now* pad = nullptr) noexcept;

private:
    struct Event
    {
        std::uint32_t generation = 0;
        std::uint8_t device = 0, size = 0;
        std::uint8_t bytes[3] {};
        bool played = false; // (its note sounds already)
        double seconds = 0.0; // (Machine Control's Locate)
    };
    struct Answer // a device's answer to the Device Inquiry
    {
        std::uint32_t generation = 0;
        std::uint8_t device = 0, size = 0;
        std::uint8_t bytes[64] {};
    };
    struct Claimed
    {
        std::string input;
        controller::Claims claims;
        bool asked = false;
        std::shared_ptr<controller::PadKeys> keys;
    };
    struct Port
    {
        std::string name;
        std::string id; // the opened device's identifier (round 190gh, hot-plug)
        // the thread that sends uses the device through a pointer of its own (`device` goes only once it is done with it)
        std::shared_ptr<void> device;
        std::unique_ptr<controller::Outbox> outbox;
    };
    void leave (Port&& port); // closed as soon as its last messages are out
    void reapLeaving();

    void send (const std::string& input, const std::uint8_t* bytes, std::size_t size);
    void apply (bool devicesChanged);
    void closeSessions();

    controller::Surface* surface = nullptr;
    controller::Library profiles;
    controller::Hub hub;
    std::vector<controller::Hub::Device> wanted; // the devices with a profile, in the list's order
    bool wantOutputs = false;
    std::map<std::string, Port> ports;           // input name -> its output port
    std::vector<Port> leaving;
    controller::PressGuard presses;
    int pressSource = 0;                         // who presses now: a Machine Control message's device, else 0
    std::atomic<bool> machineControl { true };

    friend class AudioEngine; // (holdMidiLocksForTest)
    juce::SpinLock claimLock;                    // guards `claimed` and `generation` (message thread writes, MIDI thread reads)
    std::vector<Claimed> claimed;
    std::uint32_t generation = 0;
    std::atomic<bool> anyClaimed { false };
    SpscQueue<Event, 2048> queue;                // MIDI thread -> message thread
    SpscQueue<Answer, 16> answers;
};
} // namespace lynx
