#pragma once

// Round 197a (research row 10; LYNX's own, Linux): LYNX SHARE as a client of the Non / New Session Manager (NSM, API 1.1,
// https://new-session-manager.jackaudio.org/api/). Only when NSM starts LYNX (NSM_URL is in its environment) does any of this
// run: LYNX announces itself, opens or creates the project NSM names, saves when NSM says so and tells NSM whether there are
// unsaved changes (":dirty:"). NSM ends a client with SIGTERM, which LYNX already answers without questions (a backup of
// unsaved work, round 192a).
//
// This header is the protocol only (no JUCE, no sockets), so the core tests check it: NSM_URL, the messages LYNX sends, what
// it does with the ones it gets, and where the project lives. OSC is encoded here on its own (strings and 32-bit integers are
// all NSM uses) because NSM's paths may be longer than the remote control's OSC limits (core/RemoteOsc.h) allow.

#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lynx::nsm
{
inline constexpr int apiMajor = 1, apiMinor = 1;
inline constexpr const char* capabilities = ":dirty:";
inline constexpr std::size_t maxPacket = 16384;

struct Url
{
    std::string host;
    int port = 0;
};

// "osc.udp://host:12345/" -> host, port; nothing when it is not an OSC-over-UDP URL with a port
inline std::optional<Url> parseUrl (std::string_view url)
{
    constexpr std::string_view scheme = "osc.udp://";
    if (url.substr (0, scheme.size()) != scheme)
        return std::nullopt;
    auto rest = url.substr (scheme.size());
    if (const auto slash = rest.find ('/'); slash != std::string_view::npos)
        rest = rest.substr (0, slash);
    const auto colon = rest.rfind (':');
    if (colon == std::string_view::npos || colon == 0 || colon + 1 >= rest.size())
        return std::nullopt;
    const auto portText = std::string (rest.substr (colon + 1));
    if (portText.find_first_not_of ("0123456789") != std::string::npos || portText.size() > 5)
        return std::nullopt;
    const auto port = std::atoi (portText.c_str());
    if (port <= 0 || port > 65535)
        return std::nullopt;
    auto host = std::string (rest.substr (0, colon));
    if (host.size() >= 2 && host.front() == '[' && host.back() == ']') // (an IPv6 address)
        host = host.substr (1, host.size() - 2);
    return Url { host, port };
}

struct Arg
{
    bool isString = true;
    std::string s;
    std::int32_t i = 0;
};

struct Message
{
    std::string address;
    std::vector<Arg> args;

    std::string text (std::size_t index) const { return index < args.size() && args[index].isString ? args[index].s : std::string(); }
    std::int32_t number (std::size_t index) const { return index < args.size() && ! args[index].isString ? args[index].i : 0; }
};

inline Arg str (std::string s) { return { true, std::move (s), 0 }; }
inline Arg num (std::int32_t i) { return { false, {}, i }; }

namespace detail
{
inline void putString (std::vector<std::uint8_t>& b, std::string_view s)
{
    b.insert (b.end(), s.begin(), s.end());
    do
        b.push_back (0);
    while (b.size() % 4 != 0);
}
inline bool readString (const std::uint8_t* d, std::size_t size, std::size_t& pos, std::string& out)
{
    std::size_t end = pos;
    while (end < size && d[end] != 0)
        ++end;
    if (end >= size)
        return false;
    out.assign ((const char*) d + pos, end - pos);
    pos = (end + 4) & ~(std::size_t) 3;
    return pos <= size;
}
} // namespace detail

inline std::vector<std::uint8_t> encode (const Message& m)
{
    std::vector<std::uint8_t> b;
    detail::putString (b, m.address);
    std::string tags = ",";
    for (const auto& a : m.args)
        tags += a.isString ? 's' : 'i';
    detail::putString (b, tags);
    for (const auto& a : m.args)
    {
        if (a.isString)
            detail::putString (b, a.s);
        else
            for (int shift = 24; shift >= 0; shift -= 8)
                b.push_back ((std::uint8_t) (((std::uint32_t) a.i >> shift) & 0xff));
    }
    return b;
}

// one message (NSM sends no bundles); strings, 32-bit integers, and floats (read as integers: NSM sends none) only
inline std::optional<Message> decode (const void* data, std::size_t size)
{
    if (data == nullptr || size == 0 || size > maxPacket || size % 4 != 0)
        return std::nullopt;
    const auto* d = (const std::uint8_t*) data;
    std::size_t pos = 0;
    Message m;
    if (! detail::readString (d, size, pos, m.address) || m.address.empty() || m.address.front() != '/')
        return std::nullopt;
    std::string tags;
    if (pos == size)
        return m;
    if (! detail::readString (d, size, pos, tags) || tags.empty() || tags.front() != ',')
        return std::nullopt;
    for (std::size_t t = 1; t < tags.size(); ++t)
    {
        const auto type = tags[t];
        if (type == 's' || type == 'S')
        {
            Arg a;
            if (! detail::readString (d, size, pos, a.s))
                return std::nullopt;
            m.args.push_back (std::move (a));
        }
        else if (type == 'i' || type == 'f')
        {
            if (pos + 4 > size)
                return std::nullopt;
            std::uint32_t v = ((std::uint32_t) d[pos] << 24) | ((std::uint32_t) d[pos + 1] << 16) | ((std::uint32_t) d[pos + 2] << 8) | d[pos + 3];
            pos += 4;
            m.args.push_back (num ((std::int32_t) v));
        }
        else
            return std::nullopt;
    }
    return m;
}

// --- what LYNX sends ---------------------------------------------------------------------------------------------------
inline Message announce (const std::string& executable, std::int32_t pid)
{
    return { "/nsm/server/announce", { str ("LYNX SHARE"), str (capabilities), str (executable), num (apiMajor), num (apiMinor), num (pid) } };
}
inline Message reply (const std::string& method, const std::string& text) { return { "/reply", { str (method), str (text) } }; }
inline Message error (const std::string& method, std::int32_t code, const std::string& text) { return { "/error", { str (method), num (code), str (text) } }; }
inline Message dirty (bool unsaved) { return { unsaved ? "/nsm/client/is_dirty" : "/nsm/client/is_clean", {} }; }

inline constexpr std::int32_t errGeneral = -1, errBadProject = -9, errCreateFailed = -10, errSaveFailed = -12;

// --- what LYNX gets ----------------------------------------------------------------------------------------------------
struct Event
{
    enum class Kind { none, announced, refused, open, save, loaded };
    Kind kind = Kind::none;
    std::string path, displayName, clientId; // open
    std::string text;                        // announced: the server's name; refused: its words
};

inline Event read (const Message& m)
{
    Event e;
    if (m.address == "/nsm/client/open" && m.args.size() >= 3)
    {
        e.kind = Event::Kind::open;
        e.path = m.text (0);
        e.displayName = m.text (1);
        e.clientId = m.text (2);
        if (e.path.empty() || e.path.front() != '/')
            e.kind = Event::Kind::none;
    }
    else if (m.address == "/nsm/client/save")
        e.kind = Event::Kind::save;
    else if (m.address == "/nsm/client/session_is_loaded")
        e.kind = Event::Kind::loaded;
    else if (m.address == "/reply" && m.text (0) == "/nsm/server/announce")
    {
        e.kind = Event::Kind::announced;
        e.text = m.text (2);
    }
    else if (m.address == "/error" && m.text (0) == "/nsm/server/announce")
    {
        e.kind = Event::Kind::refused;
        e.text = m.text (2);
    }
    return e;
}

// The project of an NSM client: NSM gives a path to make our own; LYNX keeps a folder there with the project file inside (its
// recordings and collected samples go beside it, as File › Save to new project folder does): <path>/<last part of path>.lynx
inline std::string projectFile (std::string path)
{
    while (path.size() > 1 && path.back() == '/')
        path.pop_back();
    const auto slash = path.rfind ('/');
    const auto last = slash == std::string::npos ? path : path.substr (slash + 1);
    return path + "/" + (last.empty() ? std::string ("project") : last) + ".lynx";
}
} // namespace lynx::nsm
