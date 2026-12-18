#pragma once

// Round 190zz-C (audit I-remoteControl:1.0:fc6f76, LYNX's own; FL Studio has no OSC): OSC 1.0 control of LYNX SHARE from
// TouchOSC, Lemur, Open Stage Control or any OSC sender. This header is the rules only (no JUCE, no sockets), so the core
// tests check them; engine/RemoteOsc.cpp is the UDP endpoint and ui/RemoteControlSettings.cpp its settings.
//
// Security, as the Remote API (engine/RemoteControl.cpp): off by default; it listens on this computer only (127.0.0.1)
// unless "Allow devices on this network" is on; a device (its IP address) must be allowed once in Settings › General ›
// Remote control › "OSC and phone remote..." before anything it sends does something (until then it is listed as
// waiting); every packet is size- and depth-limited and parsed strictly (no OSC address patterns, no arrays); each device
// is rate-limited; there is no operation that reads or writes a file.
//
// Addresses (docs/REMOTE_OSC.md; channels 1-based as the Channel rack shows them, mixer tracks as the Mixer numbers them,
// 0 = Master; continuous values 0..1 as TouchOSC faders send them, pan 0.5 = centre):
//   /lynx/play  /lynx/stop  /lynx/playpause  /lynx/record        (no argument or a non-zero one = press; 0 = release)
//   /lynx/tempo <bpm>  /lynx/tempo/up  /lynx/tempo/down           (1 BPM steps)
//   /lynx/mixer/<n>/volume|pan <0..1>  /lynx/mixer/<n>/mute|solo [0|1]   (no argument = toggle)
//   /lynx/channel/<n>/volume|pan <0..1>  /lynx/channel/<n>/mute [0|1]
//   /lynx/selected/volume|pan <0..1>  /lynx/selected/mute [0|1]  /lynx/selected/param/<k> <0..1>  (the selected
//   channel's plugin parameter k, 1-based)  /lynx/selected/next  /lynx/selected/prev
//   /lynx/sync                                                   (send me every value now)
// Feedback (to an allowed device, at its address and the reply port): the same addresses with the current values, plus
// /lynx/playing, /lynx/recording, /lynx/mixer/<n>/name and /lynx/selected/name, when they change.

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace lynx::osc
{
inline constexpr std::size_t maxPacket = 4096;  // bytes of one datagram (bigger ones are dropped unread)
inline constexpr std::size_t maxAddress = 128;  // bytes of an address
inline constexpr std::size_t maxString = 256;   // bytes of a string argument
inline constexpr std::size_t maxArgs = 16;      // arguments of one message
inline constexpr std::size_t maxMessages = 64;  // messages of one packet (bundles included)
inline constexpr int maxDepth = 4;              // bundles inside bundles
inline constexpr int maxIndex = 4096;           // channel / mixer / parameter numbers
inline constexpr int defaultPort = 8000;        // LYNX listens here (TouchOSC's default "send" port)
inline constexpr int defaultReplyPort = 9000;   // feedback goes to the device's address at this port (TouchOSC's "receive")
inline constexpr int feedbackTracks = 16;       // mixer tracks 0..15 are reported back

struct Arg
{
    char type = 'N';      // i h (integers), f d (floats), s S (strings), T F N I (no data), b (blob: its size in i)
    std::int64_t i = 0;
    double f = 0.0;
    std::string s;
    bool operator== (const Arg&) const = default;

    bool isNumber() const noexcept { return type == 'i' || type == 'h' || type == 'f' || type == 'd' || type == 'T' || type == 'F'; }
    double number() const noexcept
    {
        switch (type)
        {
            case 'i': case 'h': return (double) i;
            case 'f': case 'd': return f;
            case 'T': return 1.0;
            default: return 0.0; // (F)
        }
    }
};

struct Message
{
    std::string address;
    std::vector<Arg> args;
    bool operator== (const Message&) const = default;
};

namespace detail
{
inline std::uint32_t be32 (const std::uint8_t* p) noexcept
{
    return ((std::uint32_t) p[0] << 24) | ((std::uint32_t) p[1] << 16) | ((std::uint32_t) p[2] << 8) | (std::uint32_t) p[3];
}
inline std::uint64_t be64 (const std::uint8_t* p) noexcept { return ((std::uint64_t) be32 (p) << 32) | be32 (p + 4); }
inline std::size_t pad4 (std::size_t n) noexcept { return (n + 3) & ~(std::size_t) 3; }

// An OSC string at `pos`: NUL-terminated within `size`, at most `limit` bytes, zero-padded to 4. Moves `pos` past it.
inline bool readString (const std::uint8_t* d, std::size_t size, std::size_t& pos, std::string& out, std::size_t limit)
{
    std::size_t end = pos;
    while (end < size && d[end] != 0)
    {
        if (end - pos >= limit)
            return false;
        ++end;
    }
    if (end >= size)
        return false;
    const auto next = pad4 (end + 1);
    if (next > size)
        return false;
    for (auto k = end; k < next; ++k)
        if (d[k] != 0)
            return false;
    out.assign ((const char*) d + pos, end - pos);
    pos = next;
    return true;
}

// A plain address: '/' then printable ASCII without spaces or OSC pattern characters (patterns are not supported).
inline bool plainAddress (std::string_view a) noexcept
{
    if (a.size() < 2 || a.size() > maxAddress || a.front() != '/')
        return false;
    for (const auto c : a)
        if (c <= 0x20 || c >= 0x7f || c == '#' || c == '*' || c == ',' || c == '?' || c == '[' || c == ']' || c == '{' || c == '}')
            return false;
    return true;
}

inline bool parseMessage (const std::uint8_t* d, std::size_t size, std::vector<Message>& out)
{
    if (out.size() >= maxMessages)
        return false;
    std::size_t pos = 0;
    Message m;
    if (! readString (d, size, pos, m.address, maxAddress) || ! plainAddress (m.address))
        return false;
    if (pos == size) // (OSC 1.0 senders before the type tag string: no arguments)
    {
        out.push_back (std::move (m));
        return true;
    }
    std::string tags;
    if (! readString (d, size, pos, tags, maxArgs + 1) || tags.empty() || tags.front() != ',')
        return false;
    for (std::size_t t = 1; t < tags.size(); ++t)
    {
        Arg a;
        a.type = tags[t];
        switch (a.type)
        {
            case 'i': case 'c': case 'r': case 'm':
                if (size - pos < 4) return false;
                a.i = (std::int32_t) be32 (d + pos);
                a.type = 'i';
                pos += 4;
                break;
            case 'f':
            {
                if (size - pos < 4) return false;
                const auto bits = be32 (d + pos);
                float v;
                std::memcpy (&v, &bits, 4);
                a.f = v;
                pos += 4;
                break;
            }
            case 'h': case 't':
                if (size - pos < 8) return false;
                a.i = (std::int64_t) be64 (d + pos);
                a.type = 'h';
                pos += 8;
                break;
            case 'd':
            {
                if (size - pos < 8) return false;
                const auto bits = be64 (d + pos);
                double v;
                std::memcpy (&v, &bits, 8);
                a.f = v;
                pos += 8;
                break;
            }
            case 's': case 'S':
                if (! readString (d, size, pos, a.s, maxString)) return false;
                a.type = 's';
                break;
            case 'b':
            {
                if (size - pos < 4) return false;
                const auto n = (std::size_t) be32 (d + pos);
                pos += 4;
                if (n > size - pos || pad4 (n) > size - pos) return false;
                a.i = (std::int64_t) n; // (blobs are not used by any LYNX address: only their size is kept)
                pos += pad4 (n);
                break;
            }
            case 'T': case 'F': case 'N': case 'I':
                break;
            default: // arrays and unknown types
                return false;
        }
        m.args.push_back (std::move (a));
    }
    if (pos != size) // (strict: nothing may follow the arguments)
        return false;
    out.push_back (std::move (m));
    return true;
}

inline bool parseElement (const std::uint8_t* d, std::size_t size, std::vector<Message>& out, int depth)
{
    if (size == 0 || size % 4 != 0)
        return false;
    if (size >= 8 && std::memcmp (d, "#bundle\0", 8) == 0)
    {
        if (depth >= maxDepth || size < 16)
            return false;
        std::size_t pos = 16; // "#bundle", the time tag (ignored: everything runs at once)
        while (pos < size)
        {
            if (size - pos < 4)
                return false;
            const auto n = (std::size_t) be32 (d + pos);
            pos += 4;
            if (n == 0 || n % 4 != 0 || n > size - pos)
                return false;
            if (! parseElement (d + pos, n, out, depth + 1))
                return false;
            pos += n;
        }
        return true;
    }
    return d[0] == '/' && parseMessage (d, size, out);
}

inline void putString (std::vector<std::uint8_t>& b, std::string_view s)
{
    b.insert (b.end(), s.begin(), s.end());
    b.push_back (0);
    while (b.size() % 4 != 0)
        b.push_back (0);
}
inline void put32 (std::vector<std::uint8_t>& b, std::uint32_t v)
{
    for (int k = 3; k >= 0; --k)
        b.push_back ((std::uint8_t) (v >> (8 * k)));
}
} // namespace detail

// One datagram: a message or a bundle. All or nothing: false (and `out` empty) when anything in it is malformed or over
// a limit.
inline bool parsePacket (const void* data, std::size_t size, std::vector<Message>& out)
{
    out.clear();
    if (data == nullptr || size == 0 || size > maxPacket)
        return false;
    const bool ok = detail::parseElement ((const std::uint8_t*) data, size, out, 0);
    if (! ok)
        out.clear();
    return ok;
}

// A message as bytes (feedback, tests). Types: i, h, f, d, s, T, F, N, I (a blob 'b' is written empty).
inline std::vector<std::uint8_t> writeMessage (const Message& m)
{
    std::vector<std::uint8_t> b;
    detail::putString (b, m.address);
    std::string tags = ",";
    for (const auto& a : m.args)
        tags += a.type == 'S' ? 's' : a.type;
    detail::putString (b, tags);
    for (const auto& a : m.args)
        switch (a.type)
        {
            case 'i': detail::put32 (b, (std::uint32_t) (std::int32_t) a.i); break;
            case 'h': detail::put32 (b, (std::uint32_t) ((std::uint64_t) a.i >> 32)); detail::put32 (b, (std::uint32_t) a.i); break;
            case 'f':
            {
                const auto v = (float) a.f;
                std::uint32_t bits;
                std::memcpy (&bits, &v, 4);
                detail::put32 (b, bits);
                break;
            }
            case 'd':
            {
                std::uint64_t bits;
                std::memcpy (&bits, &a.f, 8);
                detail::put32 (b, (std::uint32_t) (bits >> 32));
                detail::put32 (b, (std::uint32_t) bits);
                break;
            }
            case 's': case 'S': detail::putString (b, a.s); break;
            case 'b': detail::put32 (b, 0); break;
            default: break;
        }
    return b;
}

inline Arg floatArg (double v) { Arg a; a.type = 'f'; a.f = v; return a; }
inline Arg intArg (std::int64_t v) { Arg a; a.type = 'i'; a.i = v; return a; }
inline Arg stringArg (std::string v) { Arg a; a.type = 's'; a.s = std::move (v); return a; }

// --- what a message asks for ------------------------------------------------------------------------------------------

enum class Op
{
    play, stop, playPause, record, tempo, tempoUp, tempoDown,
    mixerVolume, mixerPan, mixerMute, mixerSolo,
    channelVolume, channelPan, channelMute,
    selectedVolume, selectedPan, selectedMute, selectedParam, selectNext, selectPrev,
    sync
};

struct Command
{
    Op op = Op::sync;
    int index = 0;         // mixer track (0 = Master), channel (0-based), parameter (0-based)
    double value = 0.0;    // 0..1 (BPM for tempo)
    bool toggle = false;   // mute / solo without an argument
    bool operator== (const Command&) const = default;

    // continuous controls: a newer value of the same control replaces an older one that has not run yet
    bool continuous() const noexcept
    {
        return op == Op::tempo || op == Op::mixerVolume || op == Op::mixerPan || op == Op::channelVolume || op == Op::channelPan
               || op == Op::selectedVolume || op == Op::selectedPan || op == Op::selectedParam;
    }
};

namespace detail
{
inline std::vector<std::string_view> split (std::string_view a)
{
    std::vector<std::string_view> parts;
    while (! a.empty())
    {
        a.remove_prefix (1); // '/'
        const auto end = a.find ('/');
        parts.push_back (a.substr (0, end));
        a = end == std::string_view::npos ? std::string_view() : a.substr (end);
    }
    return parts;
}
inline std::optional<int> number (std::string_view s, int low, int high)
{
    int n = 0;
    if (s.empty() || s.size() > 5)
        return std::nullopt;
    const auto r = std::from_chars (s.data(), s.data() + s.size(), n);
    if (r.ec != std::errc() || r.ptr != s.data() + s.size() || n < low || n > high)
        return std::nullopt;
    return n;
}
} // namespace detail

// The command a message asks for, or nothing (an unknown address, a missing / non-finite value, a button's release).
inline std::optional<Command> decode (const Message& m)
{
    using detail::number;
    const auto p = detail::split (m.address);
    if (p.size() < 2 || p[0] != "lynx")
        return std::nullopt;
    const Arg* first = m.args.empty() ? nullptr : &m.args.front();
    const bool hasNumber = first != nullptr && first->isNumber() && std::isfinite (first->number());
    const auto press = [&] () -> bool { return first == nullptr || first->type == 'I' || (hasNumber && first->number() != 0.0); };
    const auto trigger = [&] (Op op) -> std::optional<Command> {
        if (! press())
            return std::nullopt;
        Command c;
        c.op = op;
        return c;
    };
    const auto level = [&] (Op op, int index) -> std::optional<Command> {
        if (! hasNumber)
            return std::nullopt;
        Command c;
        c.op = op;
        c.index = index;
        c.value = std::clamp (first->number(), 0.0, 1.0);
        return c;
    };
    const auto onOff = [&] (Op op, int index) -> std::optional<Command> {
        Command c;
        c.op = op;
        c.index = index;
        if (first == nullptr || first->type == 'I')
            c.toggle = true;
        else if (hasNumber)
            c.value = first->number() >= 0.5 ? 1.0 : 0.0;
        else
            return std::nullopt;
        return c;
    };
    if (p.size() == 2)
    {
        if (p[1] == "play") return trigger (Op::play);
        if (p[1] == "stop") return trigger (Op::stop);
        if (p[1] == "playpause") return trigger (Op::playPause);
        if (p[1] == "record") return trigger (Op::record);
        if (p[1] == "sync") return trigger (Op::sync);
        if (p[1] == "tempo" && hasNumber && first->number() > 0.0)
        {
            Command c;
            c.op = Op::tempo;
            c.value = first->number();
            return c;
        }
        return std::nullopt;
    }
    if (p.size() == 3 && p[1] == "tempo")
        return p[2] == "up" ? trigger (Op::tempoUp) : p[2] == "down" ? trigger (Op::tempoDown) : std::nullopt;
    if (p.size() == 4 && (p[1] == "mixer" || p[1] == "channel"))
    {
        const bool mixer = p[1] == "mixer";
        const auto n = mixer ? number (p[2], 0, maxIndex) : number (p[2], 1, maxIndex);
        if (! n)
            return std::nullopt;
        const int index = mixer ? *n : *n - 1;
        if (p[3] == "volume") return level (mixer ? Op::mixerVolume : Op::channelVolume, index);
        if (p[3] == "pan") return level (mixer ? Op::mixerPan : Op::channelPan, index);
        if (p[3] == "mute") return onOff (mixer ? Op::mixerMute : Op::channelMute, index);
        if (p[3] == "solo" && mixer) return onOff (Op::mixerSolo, index);
        return std::nullopt;
    }
    if (p[1] == "selected")
    {
        if (p.size() == 3)
        {
            if (p[2] == "volume") return level (Op::selectedVolume, 0);
            if (p[2] == "pan") return level (Op::selectedPan, 0);
            if (p[2] == "mute") return onOff (Op::selectedMute, 0);
            if (p[2] == "next") return trigger (Op::selectNext);
            if (p[2] == "prev") return trigger (Op::selectPrev);
            return std::nullopt;
        }
        if (p.size() == 4 && p[2] == "param")
            if (const auto k = number (p[3], 1, maxIndex))
                return level (Op::selectedParam, *k - 1);
    }
    return std::nullopt;
}

// The commands of a packet in order, a continuous control's older values dropped (a fader sends many per frame).
inline std::vector<Command> coalesce (const std::vector<Command>& in)
{
    std::vector<Command> out;
    for (const auto& c : in)
    {
        if (c.continuous())
        {
            const auto same = std::find_if (out.begin(), out.end(), [&c] (const Command& o) { return o.op == c.op && o.index == c.index; });
            if (same != out.end())
            {
                *same = c;
                continue;
            }
        }
        out.push_back (c);
    }
    return out;
}

// --- feedback: what changed since the last report -------------------------------------------------------------------

struct TrackState
{
    float volume = 0.0f, pan = 0.5f; // (pan 0..1)
    bool mute = false, solo = false;
    std::string name;
    bool operator== (const TrackState&) const = default;
};

struct State
{
    bool playing = false, recording = false;
    double bpm = 0.0;
    std::vector<TrackState> mixer; // tracks 0..feedbackTracks-1
    int selected = -1;             // the selected channel (0-based), -1 none
    std::string selectedName;
    float selectedVolume = 0.0f, selectedPan = 0.5f;
    bool selectedMute = false;
    bool operator== (const State&) const = default;
};

// The messages that bring a device from `before` (nullptr: knows nothing) to `now`.
inline std::vector<Message> feedback (const State* before, const State& now)
{
    std::vector<Message> out;
    const auto add = [&out] (std::string address, Arg a) { out.push_back ({ std::move (address), { std::move (a) } }); };
    const auto flag = [] (bool on) { return floatArg (on ? 1.0 : 0.0); };
    if (before == nullptr || before->playing != now.playing) add ("/lynx/playing", flag (now.playing));
    if (before == nullptr || before->recording != now.recording) add ("/lynx/recording", flag (now.recording));
    if (before == nullptr || before->bpm != now.bpm) add ("/lynx/tempo", floatArg (now.bpm));
    for (std::size_t t = 0; t < now.mixer.size(); ++t)
    {
        const auto* b = before != nullptr && t < before->mixer.size() ? &before->mixer[t] : nullptr;
        const auto& n = now.mixer[t];
        const auto base = "/lynx/mixer/" + std::to_string (t) + "/";
        if (b == nullptr || b->volume != n.volume) add (base + "volume", floatArg (n.volume));
        if (b == nullptr || b->pan != n.pan) add (base + "pan", floatArg (n.pan));
        if (b == nullptr || b->mute != n.mute) add (base + "mute", flag (n.mute));
        if (b == nullptr || b->solo != n.solo) add (base + "solo", flag (n.solo));
        if (b == nullptr || b->name != n.name) add (base + "name", stringArg (n.name.substr (0, maxString - 1)));
    }
    const bool other = before == nullptr || before->selected != now.selected;
    if (other || before->selectedName != now.selectedName) add ("/lynx/selected/name", stringArg (now.selectedName.substr (0, maxString - 1)));
    if (other || before->selectedVolume != now.selectedVolume) add ("/lynx/selected/volume", floatArg (now.selectedVolume));
    if (other || before->selectedPan != now.selectedPan) add ("/lynx/selected/pan", floatArg (now.selectedPan));
    if (other || before->selectedMute != now.selectedMute) add ("/lynx/selected/mute", flag (now.selectedMute));
    return out;
}

// --- who may send: allowed devices, waiting ones, a rate limit per device -------------------------------------------

class Gate
{
public:
    static constexpr std::size_t maxWaiting = 8, maxAllowed = 16;
    static constexpr double ratePerSecond = 400.0, burst = 800.0; // messages
    static constexpr double waitingForgetMs = 10.0 * 60.0 * 1000.0;

    enum class Verdict { accept, waiting, limited };

    struct Waiting
    {
        std::string address;
        double lastMs = 0.0;
        int packets = 0;
    };

    // A packet of `messages` messages from `address` at `nowMs`.
    Verdict admit (const std::string& address, double nowMs, std::size_t messages)
    {
        if (allowed.count (address) == 0)
        {
            note (address, nowMs);
            return Verdict::waiting;
        }
        auto& b = buckets[address];
        if (b.lastMs == 0.0)
            b.tokens = burst;
        else
            b.tokens = std::min (burst, b.tokens + std::max (0.0, nowMs - b.lastMs) * ratePerSecond / 1000.0);
        b.lastMs = nowMs;
        if (b.tokens < (double) messages)
            return Verdict::limited;
        b.tokens -= (double) messages;
        return Verdict::accept;
    }

    bool allow (const std::string& address)
    {
        if (address.empty() || address.size() > 64 || allowed.size() >= maxAllowed)
            return false;
        allowed.insert (address);
        waiting.erase (std::remove_if (waiting.begin(), waiting.end(), [&] (const Waiting& w) { return w.address == address; }), waiting.end());
        return true;
    }
    void forget (const std::string& address)
    {
        allowed.erase (address);
        buckets.erase (address);
    }
    void ignore (const std::string& address)
    {
        waiting.erase (std::remove_if (waiting.begin(), waiting.end(), [&] (const Waiting& w) { return w.address == address; }), waiting.end());
    }
    const std::set<std::string>& allowedDevices() const noexcept { return allowed; }
    std::vector<Waiting> waitingDevices (double nowMs) const
    {
        std::vector<Waiting> out;
        for (const auto& w : waiting)
            if (nowMs - w.lastMs < waitingForgetMs)
                out.push_back (w);
        return out;
    }

private:
    void note (const std::string& address, double nowMs)
    {
        if (address.empty() || address.size() > 64)
            return;
        for (auto& w : waiting)
            if (w.address == address)
            {
                w.lastMs = nowMs;
                ++w.packets;
                return;
            }
        waiting.erase (std::remove_if (waiting.begin(), waiting.end(), [nowMs] (const Waiting& w) { return nowMs - w.lastMs >= waitingForgetMs; }),
                       waiting.end());
        if (waiting.size() >= maxWaiting)
            waiting.erase (waiting.begin()); // (the oldest)
        waiting.push_back ({ address, nowMs, 1 });
    }

    struct Bucket
    {
        double tokens = 0.0, lastMs = 0.0;
    };
    std::set<std::string> allowed;
    std::vector<Waiting> waiting;
    std::map<std::string, Bucket> buckets;
};

// --- the settings (osc.txt in the settings folder) -------------------------------------------------------------------

struct Settings
{
    bool enabled = false;   // off by default
    bool lan = false;       // listen on every network interface (else 127.0.0.1 only)
    int port = defaultPort, replyPort = defaultReplyPort;
    bool feedback = true;   // send values back to allowed devices
    std::vector<std::string> allowed;
    // the phone remote (core/RemoteWeb.h, engine/RemoteWeb.cpp): a web page with transport, tempo and the mixer; off by
    // default, on the same "lan" switch
    bool web = false;
    int webPort = 8080;
    bool operator== (const Settings&) const = default;
};

inline bool validPort (int p) noexcept { return p >= 1024 && p <= 65535; }

inline std::string toText (const Settings& s)
{
    std::string t = "enabled=" + std::string (s.enabled ? "1" : "0") + "\nlan=" + (s.lan ? "1" : "0") + "\nport=" + std::to_string (s.port)
                    + "\nreply=" + std::to_string (s.replyPort) + "\nfeedback=" + (s.feedback ? "1" : "0") + "\nweb=" + (s.web ? "1" : "0")
                    + "\nwebport=" + std::to_string (s.webPort) + "\n";
    for (const auto& a : s.allowed)
        t += "allow=" + a + "\n";
    return t;
}

// Unknown lines are skipped; a missing or broken file gives the defaults (off).
inline Settings settingsFromText (std::string_view text)
{
    Settings s;
    while (! text.empty())
    {
        const auto end = text.find ('\n');
        auto line = text.substr (0, end);
        text = end == std::string_view::npos ? std::string_view() : text.substr (end + 1);
        while (! line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.remove_suffix (1);
        const auto eq = line.find ('=');
        if (eq == std::string_view::npos)
            continue;
        const auto key = line.substr (0, eq), value = line.substr (eq + 1);
        int n = 0;
        const bool isNumber = std::from_chars (value.data(), value.data() + value.size(), n).ec == std::errc();
        if (key == "enabled") s.enabled = value == "1";
        else if (key == "lan") s.lan = value == "1";
        else if (key == "feedback") s.feedback = value != "0";
        else if (key == "port" && isNumber && validPort (n)) s.port = n;
        else if (key == "reply" && isNumber && validPort (n)) s.replyPort = n;
        else if (key == "web") s.web = value == "1";
        else if (key == "webport" && isNumber && validPort (n)) s.webPort = n;
        else if (key == "allow" && ! value.empty() && value.size() <= 64 && s.allowed.size() < Gate::maxAllowed
                 && std::all_of (value.begin(), value.end(), [] (char c) { return std::isxdigit ((unsigned char) c) || c == '.' || c == ':'; })
                 && std::find (s.allowed.begin(), s.allowed.end(), std::string (value)) == s.allowed.end())
            s.allowed.emplace_back (value);
    }
    return s;
}
} // namespace lynx::osc
