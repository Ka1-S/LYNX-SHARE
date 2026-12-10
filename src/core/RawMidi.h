#pragma once

// Issue #474 (round 190xm): raw MIDI ports on Linux (ALSA's rawmidi devices, /dev/snd/midiC<card>D<device>). Some
// kernels are built without ALSA's sequencer (Armbian: no /dev/snd/seq), and JUCE lists Linux MIDI through the
// sequencer only, so no device showed up although the port works (LMMS's "ALSA Raw-MIDI", device hw:1,0). LYNX then
// lists the raw ports itself, and a port can be added by hand ("hw:1,0" or "/dev/snd/midiC1D0"). This part has no
// system calls: the names, the port list from a directory listing, the byte stream parser and the error classes.

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace lynx::rawmidi
{
struct Address
{
    int card = -1, device = 0, subdevice = -1; // subdevice −1 = any
    bool operator== (const Address&) const = default;
};

// "hw:1,0", "hw:1,0,0", "hw:1" (device 0), "/dev/snd/midiC1D0", "midiC1D0" (spaces around are ignored); nothing for
// anything else. Cards and devices 0…31, subdevices 0…127.
std::optional<Address> parse (const std::string& text);

std::string alsaName (const Address& a);   // "hw:1,0" (or "hw:1,0,2" with a subdevice)
std::string devicePath (const Address& a); // "/dev/snd/midiC1D0"

// The name LYNX gives the port in its device lists (the key of its MIDI settings): "<card name> (raw hw:1,0)", or
// "Raw MIDI (hw:1,0)" without a card name. Always distinct from the sequencer's names.
std::string portName (const Address& a, const std::string& cardName);

// The raw ports among the entries of /dev/snd (names such as "midiC1D0"), sorted by card and device.
std::vector<Address> portsIn (const std::vector<std::string>& devSndEntries);

// One port of the list: the ports found (when they are listed) and the ones added by hand (also when absent).
struct Port
{
    Address address;
    std::string name;
    bool manual = false;  // added by hand (Settings › MIDI › Add raw device)
    bool present = true;  // its device node exists
    bool operator== (const Port&) const = default;
};
// `found`: the ports on the system, each with its card's name (empty when unknown); `listFound`: whether they are listed
// by themselves (when the sequencer is missing); `manual`: the saved hand-added ports ("hw:1,0" texts). A manual port
// that is also found is listed once (as manual).
std::vector<Port> listPorts (const std::vector<std::pair<Address, std::string>>& found, bool listFound, const std::vector<std::string>& manual);

// The saved hand-added list with `text` added (normalised to "hw:X,Y"); false when it does not parse or is already there.
bool addManual (std::vector<std::string>& manual, const std::string& text);
bool removeManual (std::vector<std::string>& manual, const std::string& text);

// Why a port did not open (from the negative errno ALSA returns)
enum class Error
{
    none,
    busy,        // EBUSY: another program holds the port (a raw port opens in one program at a time)
    notFound,    // ENOENT / ENODEV / ENXIO: no such port (unplugged, or a wrong number)
    permission,  // EACCES / EPERM: the user is not in the "audio" group
    other
};
Error classify (int negativeErrno) noexcept;

// MIDI 1.0 byte stream → whole messages: running status, real-time bytes (F8…FF) passed on at once even inside another
// message, system exclusive F0…F7 as one message (cut at `maxSysex` bytes), stray data bytes dropped. A status byte
// that interrupts an unfinished message drops it.
class Parser
{
public:
    using Sink = std::function<void (const std::uint8_t* data, int size)>;

    explicit Parser (std::size_t maxSysex = 65536) : sysexLimit (maxSysex) {}
    void feed (const std::uint8_t* data, std::size_t size, const Sink& sink);
    void reset() noexcept;

    static int lengthOf (std::uint8_t status) noexcept; // the message's length (1…3; 0 = sysex / not a status)

private:
    std::uint8_t running = 0;
    std::uint8_t message[3] {};
    int have = 0, need = 0;
    bool inSysex = false, sysexOverflow = false;
    std::vector<std::uint8_t> sysex;
    std::size_t sysexLimit;
};
} // namespace lynx::rawmidi
