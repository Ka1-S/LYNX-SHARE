#include "core/RawMidi.h"

// Issue #474 (round 190xm): see the header.

#include <algorithm>
#include <cctype>
#include <cerrno>

namespace lynx::rawmidi
{
namespace
{
std::string trim (const std::string& s)
{
    auto a = s.find_first_not_of (" \t\r\n");
    if (a == std::string::npos)
        return {};
    auto b = s.find_last_not_of (" \t\r\n");
    return s.substr (a, b - a + 1);
}

// a whole decimal number 0…limit at s[i…], moving i past it
bool number (const std::string& s, std::size_t& i, int limit, int& out)
{
    if (i >= s.size() || ! std::isdigit ((unsigned char) s[i]))
        return false;
    long v = 0;
    while (i < s.size() && std::isdigit ((unsigned char) s[i]))
    {
        v = v * 10 + (s[i] - '0');
        if (v > limit)
            return false;
        ++i;
    }
    out = (int) v;
    return true;
}

constexpr int maxCard = 31, maxDevice = 31, maxSubdevice = 127;
} // namespace

std::optional<Address> parse (const std::string& text)
{
    auto s = trim (text);
    Address a;
    std::size_t i = 0;
    if (s.rfind ("hw:", 0) == 0)
    {
        i = 3;
        if (! number (s, i, maxCard, a.card))
            return std::nullopt;
        if (i < s.size())
        {
            if (s[i] != ',' || ! number (s, ++i, maxDevice, a.device))
                return std::nullopt;
            if (i < s.size())
            {
                if (s[i] != ',' || ! number (s, ++i, maxSubdevice, a.subdevice))
                    return std::nullopt;
            }
        }
        return i == s.size() ? std::optional<Address> (a) : std::nullopt;
    }
    if (s.rfind ("/dev/snd/", 0) == 0)
        s = s.substr (9);
    if (s.rfind ("midiC", 0) != 0)
        return std::nullopt;
    i = 5;
    if (! number (s, i, maxCard, a.card) || i >= s.size() || s[i] != 'D' || ! number (s, ++i, maxDevice, a.device))
        return std::nullopt;
    return i == s.size() ? std::optional<Address> (a) : std::nullopt;
}

std::string alsaName (const Address& a)
{
    auto s = "hw:" + std::to_string (a.card) + "," + std::to_string (a.device);
    if (a.subdevice >= 0)
        s += "," + std::to_string (a.subdevice);
    return s;
}

std::string devicePath (const Address& a) { return "/dev/snd/midiC" + std::to_string (a.card) + "D" + std::to_string (a.device); }

std::string portName (const Address& a, const std::string& cardName)
{
    const auto card = trim (cardName);
    return card.empty() ? "Raw MIDI (" + alsaName (a) + ")" : card + " (raw " + alsaName (a) + ")";
}

std::vector<Address> portsIn (const std::vector<std::string>& entries)
{
    std::vector<Address> out;
    for (const auto& e : entries)
        if (e.rfind ("midiC", 0) == 0)
            if (const auto a = parse (e); a && std::find (out.begin(), out.end(), *a) == out.end())
                out.push_back (*a);
    std::sort (out.begin(), out.end(), [] (const Address& x, const Address& y) {
        return x.card != y.card ? x.card < y.card : x.device < y.device;
    });
    return out;
}

std::vector<Port> listPorts (const std::vector<std::pair<Address, std::string>>& found, bool listFound, const std::vector<std::string>& manual)
{
    std::vector<Port> out;
    const auto cardName = [&found] (const Address& a) {
        for (const auto& [f, name] : found)
            if (f.card == a.card && f.device == a.device)
                return name;
        return std::string();
    };
    const auto isFound = [&found] (const Address& a) {
        return std::any_of (found.begin(), found.end(), [&a] (const auto& f) { return f.first.card == a.card && f.first.device == a.device; });
    };
    if (listFound)
        for (const auto& [a, name] : found)
            out.push_back ({ a, portName (a, name), false, true });
    for (const auto& text : manual)
    {
        const auto a = parse (text);
        if (! a)
            continue;
        const auto same = std::find_if (out.begin(), out.end(), [&a] (const Port& p) { return p.address.card == a->card && p.address.device == a->device; });
        if (same != out.end())
        {
            same->manual = true;
            continue;
        }
        out.push_back ({ *a, portName (*a, cardName (*a)), true, isFound (*a) });
    }
    return out;
}

bool addManual (std::vector<std::string>& manual, const std::string& text)
{
    const auto a = parse (text);
    if (! a)
        return false;
    const auto name = alsaName (*a);
    for (const auto& m : manual)
        if (const auto b = parse (m); b && b->card == a->card && b->device == a->device)
            return false;
    manual.push_back (name);
    return true;
}

bool removeManual (std::vector<std::string>& manual, const std::string& text)
{
    const auto a = parse (text);
    const auto before = manual.size();
    manual.erase (std::remove_if (manual.begin(), manual.end(), [&] (const std::string& m) {
                      const auto b = parse (m);
                      return m == text || (a && b && a->card == b->card && a->device == b->device);
                  }),
                  manual.end());
    return manual.size() != before;
}

Error classify (int e) noexcept
{
    if (e >= 0)
        return Error::none;
    switch (-e)
    {
        case EBUSY: return Error::busy;
        case ENOENT: case ENODEV: case ENXIO: return Error::notFound;
        case EACCES: case EPERM: return Error::permission;
        default: return Error::other;
    }
}

int Parser::lengthOf (std::uint8_t status) noexcept
{
    if (status < 0x80)
        return 0;
    if (status < 0xf0)
        return (status & 0xe0) == 0xc0 ? 2 : 3; // program change / channel pressure: 2
    switch (status)
    {
        case 0xf0: return 0; // sysex
        case 0xf1: case 0xf3: return 2;
        case 0xf2: return 3;
        default: return 1; // F4 F5 F6 F7 and the real-time bytes
    }
}

void Parser::reset() noexcept
{
    running = 0;
    have = need = 0;
    inSysex = sysexOverflow = false;
    sysex.clear();
}

void Parser::feed (const std::uint8_t* data, std::size_t size, const Sink& sink)
{
    for (std::size_t k = 0; k < size; ++k)
    {
        const auto b = data[k];
        if (b >= 0xf8) // real time: at once, anywhere
        {
            sink (&b, 1);
            continue;
        }
        if (inSysex)
        {
            if (b < 0x80)
            {
                if (sysex.size() < sysexLimit)
                    sysex.push_back (b);
                else
                    sysexOverflow = true;
                continue;
            }
            // F7 ends it; any other status ends it too (the sysex is passed on with an F7, then the status is read)
            if (sysex.size() < sysexLimit + 1)
                sysex.push_back (0xf7);
            sink (sysex.data(), (int) sysex.size());
            sysex.clear();
            inSysex = false;
            sysexOverflow = false;
            if (b == 0xf7)
                continue;
        }
        if (b == 0xf0)
        {
            inSysex = true;
            running = 0;
            have = need = 0;
            sysex.clear();
            sysex.push_back (b);
            continue;
        }
        if (b >= 0x80)
        {
            need = lengthOf (b);
            running = b < 0xf0 ? b : 0; // (system common bytes clear the running status)
            message[0] = b;
            have = 1;
            if (b == 0xf7) // (a stray end of sysex)
            {
                have = need = 0;
                continue;
            }
            if (have == need)
            {
                sink (message, have);
                have = need = 0;
            }
            continue;
        }
        // a data byte
        if (have == 0)
        {
            if (running == 0)
                continue; // stray
            message[0] = running;
            need = lengthOf (running);
            have = 1;
        }
        message[have++] = b;
        if (have >= need)
        {
            sink (message, need);
            have = 0;
            need = 0;
        }
    }
}
} // namespace lynx::rawmidi
