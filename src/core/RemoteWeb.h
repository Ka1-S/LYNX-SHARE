#pragma once

// Round 190zz-C (audit I-remoteControl:0.8:6ea82d, LYNX's own; the FL Studio Remote idea, built the LYNX way): the phone
// remote's rules — a small web page that LYNX SHARE serves itself (engine/RemoteWeb.cpp) so a phone or tablet on the
// same network gets transport, tempo and the mixer in its browser, with nothing to install. No JUCE here, so the core
// tests check it.
//
// Security first: off by default; on this computer only (127.0.0.1) unless "Allow devices on this network" is on; a
// browser must type the 6-digit pairing code LYNX shows (a new code every time the remote is turned on) and then holds
// a random token (at most 8 at a time, forgotten after 12 idle hours, all forgotten when the remote is turned off);
// 5 wrong codes in a minute lock pairing for a minute; the Host header must be an address or "localhost" (no DNS
// rebinding) and a POST's Origin, when sent, must be that same host; requests are size- and time-limited; the page can
// only send the OSC endpoint's commands (core/RemoteOsc.h: transport, tempo, mixer, the selected channel) — there is
// no route that reads or writes a file.

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "core/RemoteOsc.h"

namespace lynx::remoteweb
{
inline constexpr std::size_t maxHead = 4096, maxBody = 1024;
inline constexpr int defaultPort = 8080;
inline constexpr std::size_t maxTokens = 8;
inline constexpr double tokenIdleMs = 12.0 * 3600.0 * 1000.0;
inline constexpr int maxFailures = 5;
inline constexpr double failureWindowMs = 60.0 * 1000.0, lockMs = 60.0 * 1000.0;

struct Request
{
    std::string method, path, host, origin, token;
    std::size_t contentLength = 0;
};

namespace detail
{
inline std::string lower (std::string_view s)
{
    std::string out (s);
    std::transform (out.begin(), out.end(), out.begin(), [] (unsigned char c) { return (char) std::tolower (c); });
    return out;
}
inline std::string_view trim (std::string_view s)
{
    while (! s.empty() && (s.front() == ' ' || s.front() == '\t'))
        s.remove_prefix (1);
    while (! s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r'))
        s.remove_suffix (1);
    return s;
}
} // namespace detail

// The request line and headers (everything before the blank line). false = malformed or over a limit.
inline bool parseHead (std::string_view head, Request& r)
{
    if (head.size() > maxHead)
        return false;
    const auto firstEnd = head.find ("\r\n");
    const auto first = head.substr (0, firstEnd);
    const auto sp1 = first.find (' ');
    const auto sp2 = sp1 == std::string_view::npos ? sp1 : first.find (' ', sp1 + 1);
    if (sp1 == std::string_view::npos || sp2 == std::string_view::npos)
        return false;
    r.method = std::string (first.substr (0, sp1));
    r.path = std::string (first.substr (sp1 + 1, sp2 - sp1 - 1));
    const auto version = first.substr (sp2 + 1);
    if ((r.method != "GET" && r.method != "POST") || r.path.empty() || r.path.front() != '/' || r.path.size() > 256
        || (version != "HTTP/1.1" && version != "HTTP/1.0"))
        return false;
    for (const auto c : r.path)
        if ((unsigned char) c <= 0x20 || (unsigned char) c >= 0x7f)
            return false;
    auto rest = firstEnd == std::string_view::npos ? std::string_view() : head.substr (firstEnd + 2);
    int headers = 0;
    while (! rest.empty())
    {
        const auto end = rest.find ("\r\n");
        const auto line = rest.substr (0, end);
        rest = end == std::string_view::npos ? std::string_view() : rest.substr (end + 2);
        if (line.empty())
            continue;
        if (++headers > 64)
            return false;
        const auto colon = line.find (':');
        if (colon == std::string_view::npos || colon == 0)
            return false;
        const auto name = detail::lower (line.substr (0, colon));
        const auto value = detail::trim (line.substr (colon + 1));
        if (name == "host") r.host = std::string (value);
        else if (name == "origin") r.origin = std::string (value);
        else if (name == "x-lynx-token") r.token = std::string (value);
        else if (name == "content-length")
        {
            std::size_t n = 0;
            const auto res = std::from_chars (value.data(), value.data() + value.size(), n);
            if (res.ec != std::errc() || res.ptr != value.data() + value.size() || n > maxBody)
                return false;
            r.contentLength = n;
        }
        else if (name == "transfer-encoding")
            return false; // (no chunked bodies)
    }
    return true;
}

// The Host header names an address (IPv4, [IPv6]) or localhost, with an optional port: a name that a DNS server could
// point here (DNS rebinding from a web page) is refused.
inline bool hostAllowed (std::string_view host)
{
    if (host.empty() || host.size() > 64)
        return false;
    if (host.front() == '[')
    {
        const auto close = host.find (']');
        if (close == std::string_view::npos)
            return false;
        const auto inner = host.substr (1, close - 1);
        const auto after = host.substr (close + 1);
        if (inner.empty() || ! std::all_of (inner.begin(), inner.end(), [] (char c) { return std::isxdigit ((unsigned char) c) || c == ':' || c == '.'; }))
            return false;
        return after.empty() || (after.front() == ':' && after.size() > 1 && std::all_of (after.begin() + 1, after.end(), [] (char c) { return std::isdigit ((unsigned char) c); }));
    }
    const auto colon = host.find (':');
    const auto name = host.substr (0, colon);
    if (colon != std::string_view::npos)
    {
        const auto port = host.substr (colon + 1);
        if (port.empty() || ! std::all_of (port.begin(), port.end(), [] (char c) { return std::isdigit ((unsigned char) c); }))
            return false;
    }
    if (detail::lower (name) == "localhost")
        return true;
    int dots = 0;
    for (const auto c : name)
        if (c == '.') ++dots;
        else if (! std::isdigit ((unsigned char) c)) return false;
    return dots == 3;
}

// A POST's Origin (when the browser sends one) is this page's own.
inline bool originAllowed (const Request& r)
{
    return r.origin.empty() || detail::lower (r.origin) == "http://" + detail::lower (r.host);
}

// Pairing codes and tokens. Times in ms (any monotonic clock); `random` gives fresh random hex (the OS source).
class Pairing
{
public:
    explicit Pairing (std::string code) : pairingCode (std::move (code)) {}

    const std::string& code() const noexcept { return pairingCode; }

    enum class Result { paired, wrong, locked };
    // A browser typed `typed`: a new token in `token` when it is the code.
    Result pair (std::string_view typed, double nowMs, const std::string& newToken, std::string& token)
    {
        while (! failures.empty() && nowMs - failures.front() > failureWindowMs)
            failures.pop_front();
        if (nowMs < lockedUntil)
            return Result::locked;
        if (! sameCode (typed))
        {
            failures.push_back (nowMs);
            if ((int) failures.size() >= maxFailures)
            {
                lockedUntil = nowMs + lockMs;
                failures.clear();
            }
            return Result::wrong;
        }
        failures.clear();
        expire (nowMs);
        if (tokens.size() >= maxTokens) // (the one idle longest makes room)
            tokens.erase (std::min_element (tokens.begin(), tokens.end(), [] (const auto& a, const auto& b) { return a.second < b.second; }));
        tokens[newToken] = nowMs;
        token = newToken;
        return Result::paired;
    }

    bool valid (const std::string& token, double nowMs)
    {
        expire (nowMs);
        const auto it = tokens.find (token);
        if (token.size() != 64 || it == tokens.end())
            return false;
        it->second = nowMs;
        return true;
    }

    std::size_t pairedCount() const noexcept { return tokens.size(); }
    void forgetAll() { tokens.clear(); }

private:
    bool sameCode (std::string_view typed) const noexcept
    {
        if (typed.size() != pairingCode.size())
            return false;
        unsigned diff = 0;
        for (std::size_t i = 0; i < typed.size(); ++i)
            diff |= (unsigned char) typed[i] ^ (unsigned char) pairingCode[i];
        return diff == 0;
    }
    void expire (double nowMs)
    {
        for (auto it = tokens.begin(); it != tokens.end();)
            it = nowMs - it->second > tokenIdleMs ? tokens.erase (it) : std::next (it);
    }

    std::string pairingCode;
    std::map<std::string, double> tokens;
    std::deque<double> failures;
    double lockedUntil = 0.0;
};

// A 6-digit code from random hex (at least 8 digits of it).
inline std::string codeFromHex (std::string_view hex)
{
    std::uint32_t n = 0;
    std::from_chars (hex.data(), hex.data() + std::min<std::size_t> (8, hex.size()), n, 16);
    char buffer[8];
    std::snprintf (buffer, sizeof (buffer), "%06u", (unsigned) (n % 1000000u));
    return buffer;
}

// "-12.5", "0.75", "120": a plain decimal number (no exponent, at most 24 characters; no locale involved).
inline std::optional<double> decimal (std::string_view s)
{
    if (s.empty() || s.size() > 24)
        return std::nullopt;
    bool negative = false;
    if (s.front() == '-')
    {
        negative = true;
        s.remove_prefix (1);
    }
    double whole = 0.0, scale = 1.0;
    bool digits = false, point = false;
    for (const auto c : s)
    {
        if (c == '.' && ! point) { point = true; continue; }
        if (c < '0' || c > '9')
            return std::nullopt;
        digits = true;
        if (point) { scale /= 10.0; whole += (c - '0') * scale; }
        else whole = whole * 10.0 + (c - '0');
    }
    if (! digits)
        return std::nullopt;
    return negative ? -whole : whole;
}

// A form body "a=/lynx/mixer/1/volume&v=0.5" (the page's commands): the OSC message it stands for.
inline std::optional<osc::Message> messageFromForm (std::string_view body)
{
    std::string address, value;
    bool hasValue = false;
    while (! body.empty())
    {
        const auto amp = body.find ('&');
        const auto pair = body.substr (0, amp);
        body = amp == std::string_view::npos ? std::string_view() : body.substr (amp + 1);
        const auto eq = pair.find ('=');
        if (eq == std::string_view::npos)
            return std::nullopt;
        std::string decoded;
        for (std::size_t i = eq + 1; i < pair.size(); ++i)
        {
            if (pair[i] == '%' && i + 2 < pair.size())
            {
                unsigned v = 0;
                if (std::from_chars (pair.data() + i + 1, pair.data() + i + 3, v, 16).ec != std::errc())
                    return std::nullopt;
                decoded += (char) v;
                i += 2;
            }
            else decoded += pair[i] == '+' ? ' ' : pair[i];
        }
        const auto key = pair.substr (0, eq);
        if (key == "a") address = decoded;
        else if (key == "v") { value = decoded; hasValue = true; }
        else return std::nullopt;
    }
    if (! osc::detail::plainAddress (address))
        return std::nullopt;
    osc::Message m;
    m.address = address;
    if (hasValue)
    {
        const auto v = decimal (value);
        if (! v)
            return std::nullopt;
        m.args.push_back (osc::floatArg (*v));
    }
    return m;
}

inline std::string jsonString (std::string_view s)
{
    std::string out = "\"";
    for (const auto c : s)
    {
        const auto u = (unsigned char) c;
        if (c == '"' || c == '\\') { out += '\\'; out += c; }
        else if (u < 0x20)
        {
            char b[8];
            std::snprintf (b, sizeof (b), "\\u%04x", u);
            out += b;
        }
        else out += c;
    }
    return out + "\"";
}

inline std::string number (double v)
{
    char b[32];
    std::snprintf (b, sizeof (b), "%.4f", std::isfinite (v) ? v : 0.0);
    return b;
}

// What /state answers: the feedback's values as JSON.
inline std::string stateJson (const osc::State& s)
{
    std::string j = "{\"playing\":" + std::string (s.playing ? "true" : "false") + ",\"recording\":" + (s.recording ? "true" : "false")
                    + ",\"bpm\":" + number (s.bpm) + ",\"mixer\":[";
    for (std::size_t t = 0; t < s.mixer.size(); ++t)
    {
        const auto& m = s.mixer[t];
        j += (t > 0 ? "," : "") + std::string ("{\"n\":") + std::to_string (t) + ",\"name\":" + jsonString (m.name) + ",\"volume\":" + number (m.volume)
             + ",\"pan\":" + number (m.pan) + ",\"mute\":" + (m.mute ? "true" : "false") + ",\"solo\":" + (m.solo ? "true" : "false") + "}";
    }
    j += "],\"selected\":{\"index\":" + std::to_string (s.selected) + ",\"name\":" + jsonString (s.selectedName) + ",\"volume\":"
         + number (s.selectedVolume) + ",\"pan\":" + number (s.selectedPan) + ",\"mute\":" + (s.selectedMute ? "true" : "false") + "}}";
    return j;
}
} // namespace lynx::remoteweb
