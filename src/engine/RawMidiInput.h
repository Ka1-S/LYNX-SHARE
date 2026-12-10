#pragma once

// Issue #474 (round 190xm): LYNX's own raw MIDI inputs on Linux (ALSA's snd_rawmidi API; JUCE's Linux MIDI goes through
// ALSA's sequencer only, which some kernels — Armbian's — do not have). Each open port has a reader thread that parses
// the bytes (rawmidi::Parser) into messages and hands them to the engine's MIDI input path, as JUCE's devices do. On
// other systems nothing is listed and nothing opens. Names and parsing: core/RawMidi.h.

#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

#include "core/RawMidi.h"

namespace lynx
{
class RawMidiInputs
{
public:
    // the message thread of the port (not the message thread of the app): queues and atomics only
    using Callback = std::function<void (const std::string& name, const juce::MidiMessage& message)>;

    explicit RawMidiInputs (Callback onMessage);
    ~RawMidiInputs();

    static bool supported() noexcept; // Linux with ALSA

    // Whether ALSA's sequencer is there (/dev/snd/seq); without it the raw ports are listed by themselves
    static bool sequencerPresent();

    // The raw ports to list now: the system's (when the sequencer is missing, or `always`) and the hand-added ones.
    static std::vector<rawmidi::Port> list (const std::vector<std::string>& manual, bool always);

    // Tests (and --snapshot): the system's ports (with their card names) and whether the sequencer exists, instead of
    // reading /dev/snd. Set both or neither.
    struct Stand
    {
        std::function<std::vector<std::pair<rawmidi::Address, std::string>>()> ports;
        std::function<bool()> sequencer;
    };
    static Stand& stand();

    static std::string idOf (const rawmidi::Port& p) { return "raw:" + rawmidi::alsaName (p.address); }
    static bool isRawId (const std::string& id) { return id.rfind ("raw:", 0) == 0; }

    // Opens the port (its reader thread starts); false with the reason in error() when it could not open
    bool open (const rawmidi::Port& port);
    void close (const std::string& id);
    void closeAll();
    bool isOpen (const std::string& id) const;             // (a port whose reader stopped on an error is not open)
    rawmidi::Error error (const std::string& name) const; // the last error of the port with this name (none when fine)
    std::vector<std::string> openNames() const;

private:
    struct Reader;
    Callback callback;
    mutable std::mutex lock;
    std::map<std::string, std::unique_ptr<Reader>> readers; // by id
    std::map<std::string, rawmidi::Error> errors;            // by name
};
} // namespace lynx
