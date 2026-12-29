#pragma once

// Round 195o: LYNX's own WebSocket client pieces (RFC 6455), for Linux systems whose libcurl has no WebSockets.
// Ubuntu 24.04's libcurl 8.5 (and Debian 12's 7.88, Ubuntu 22.04's 7.81) is built without them: curl_ws_recv / curl_ws_send
// are there but the wss:// scheme is unknown, so a live session could not connect at all ("The connection to the session
// was lost", 0.1.35.1 too; round 195o's stock Ubuntu 24.04 row). engine/LiveLink then opens the TLS connection with the
// system's libcurl as before (CONNECT_ONLY = 1: its TLS, its certificate store) and speaks WebSocket over it with these
// pieces: the upgrade request and the check of its answer, client frames (masked), and a decoder of the server's frames.
// No JUCE here, so the core suite tests it (tests/WsFrames195oTests.inc).

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

namespace lynx::wsframes
{
enum Opcode : std::uint8_t
{
    continuation = 0x0,
    text = 0x1,
    binary = 0x2,
    close = 0x8,
    ping = 0x9,
    pong = 0xA
};

// SHA-1 (only for Sec-WebSocket-Accept, as RFC 6455 §4.2.2 asks: not used for anything that needs a strong hash)
inline std::array<std::uint8_t, 20> sha1 (const std::string& text)
{
    std::uint32_t h[5] = { 0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u };
    std::vector<std::uint8_t> m (text.begin(), text.end());
    const std::uint64_t bits = (std::uint64_t) m.size() * 8;
    m.push_back (0x80);
    while (m.size() % 64 != 56)
        m.push_back (0);
    for (int i = 7; i >= 0; --i)
        m.push_back ((std::uint8_t) (bits >> (i * 8)));
    auto rol = [] (std::uint32_t v, int n) { return (v << n) | (v >> (32 - n)); };
    for (std::size_t block = 0; block < m.size(); block += 64)
    {
        std::uint32_t w[80];
        for (int i = 0; i < 16; ++i)
            w[i] = (std::uint32_t) m[block + 4 * i] << 24 | (std::uint32_t) m[block + 4 * i + 1] << 16 | (std::uint32_t) m[block + 4 * i + 2] << 8
                 | (std::uint32_t) m[block + 4 * i + 3];
        for (int i = 16; i < 80; ++i)
            w[i] = rol (w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; ++i)
        {
            std::uint32_t f, k;
            if (i < 20)
                f = (b & c) | (~b & d), k = 0x5A827999u;
            else if (i < 40)
                f = b ^ c ^ d, k = 0x6ED9EBA1u;
            else if (i < 60)
                f = (b & c) | (b & d) | (c & d), k = 0x8F1BBCDCu;
            else
                f = b ^ c ^ d, k = 0xCA62C1D6u;
            const auto t = rol (a, 5) + f + e + k + w[i];
            e = d, d = c, c = rol (b, 30), b = a, a = t;
        }
        h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e;
    }
    std::array<std::uint8_t, 20> out {};
    for (int i = 0; i < 20; ++i)
        out[(std::size_t) i] = (std::uint8_t) (h[i / 4] >> (24 - 8 * (i % 4)));
    return out;
}

inline std::string base64 (const std::uint8_t* data, std::size_t size)
{
    static const char* abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (std::size_t i = 0; i < size; i += 3)
    {
        const std::uint32_t v = (std::uint32_t) data[i] << 16 | (i + 1 < size ? (std::uint32_t) data[i + 1] << 8 : 0) | (i + 2 < size ? data[i + 2] : 0);
        out += abc[(v >> 18) & 63];
        out += abc[(v >> 12) & 63];
        out += i + 1 < size ? abc[(v >> 6) & 63] : '=';
        out += i + 2 < size ? abc[v & 63] : '=';
    }
    return out;
}

// the answer a server must give to this key (RFC 6455 §1.3)
inline std::string acceptFor (const std::string& key)
{
    const auto digest = sha1 (key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11");
    return base64 (digest.data(), digest.size());
}

struct Url
{
    std::string scheme, host, target; // target: path and query, at least "/"
    bool secure = false;
};

// "wss://host[:port]/path?query" (or ws://) -> the parts; the https:// / http:// form is what curl connects to
inline std::optional<Url> parseUrl (const std::string& url)
{
    Url u;
    std::size_t rest = 0;
    if (url.rfind ("wss://", 0) == 0)
        u.secure = true, rest = 6;
    else if (url.rfind ("ws://", 0) == 0)
        rest = 5;
    else
        return std::nullopt;
    const auto slash = url.find_first_of ("/?", rest);
    u.host = url.substr (rest, slash == std::string::npos ? std::string::npos : slash - rest);
    u.target = slash == std::string::npos ? "/" : url.substr (slash);
    if (! u.target.empty() && u.target[0] == '?')
        u.target = "/" + u.target;
    if (u.host.empty() || u.host.find_first_of (" \r\n@") != std::string::npos || u.target.find_first_of (" \r\n") != std::string::npos)
        return std::nullopt;
    u.scheme = u.secure ? "https" : "http";
    return u;
}

// the relay's two headers, only with a token: a connection without one (Twitch's EventSub chat, round 195s) asks for no
// subprotocol and sends no empty Bearer
inline std::vector<std::string> relayHeaders (const std::string& token)
{
    if (token.empty())
        return {};
    return { "Authorization: Bearer " + token, "Sec-WebSocket-Protocol: lynx-relay.v1" };
}

inline std::string upgradeRequest (const Url& u, const std::string& key, const std::vector<std::string>& headers, const std::string& userAgent)
{
    std::string r = "GET " + u.target + " HTTP/1.1\r\nHost: " + u.host + "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: " + key
                   + "\r\nSec-WebSocket-Version: 13\r\n";
    if (! userAgent.empty())
        r += "User-Agent: " + userAgent + "\r\n";
    for (const auto& h : headers)
        if (h.find_first_of ("\r\n") == std::string::npos)
            r += h + "\r\n";
    return r + "\r\n";
}

struct UpgradeAnswer
{
    int status = 0;            // the HTTP status (101 when it worked; 0: not an HTTP answer)
    bool accepted = false;     // 101 with Upgrade: websocket and the right Sec-WebSocket-Accept
    std::size_t headerEnd = 0; // where the frames begin (bytes after the blank line belong to the WebSocket)
};

// the server's answer, once `bytes` holds its blank line (std::nullopt while it does not yet; at most 16 KiB of headers)
inline std::optional<UpgradeAnswer> readUpgradeAnswer (const std::string& bytes, const std::string& key)
{
    const auto end = bytes.find ("\r\n\r\n");
    if (end == std::string::npos)
    {
        if (bytes.size() > 16384)
            return UpgradeAnswer {};
        return std::nullopt;
    }
    UpgradeAnswer a;
    a.headerEnd = end + 4;
    const auto head = bytes.substr (0, end);
    if (head.rfind ("HTTP/1.", 0) != 0 || head.size() < 12)
        return a;
    a.status = std::atoi (head.c_str() + 9);
    auto lower = [] (std::string s) {
        for (auto& c : s)
            c = (char) (c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
        return s;
    };
    bool upgrade = false, accept = false;
    std::size_t at = head.find ("\r\n");
    while (at != std::string::npos && at < head.size())
    {
        const auto next = head.find ("\r\n", at + 2);
        const auto line = head.substr (at + 2, next == std::string::npos ? std::string::npos : next - at - 2);
        const auto colon = line.find (':');
        if (colon != std::string::npos)
        {
            const auto name = lower (line.substr (0, colon));
            auto value = line.substr (colon + 1);
            while (! value.empty() && (value.front() == ' ' || value.front() == '\t'))
                value.erase (value.begin());
            while (! value.empty() && (value.back() == ' ' || value.back() == '\t'))
                value.pop_back();
            if (name == "upgrade" && lower (value) == "websocket")
                upgrade = true;
            if (name == "sec-websocket-accept" && value == acceptFor (key))
                accept = true;
        }
        at = next;
    }
    a.accepted = a.status == 101 && upgrade && accept;
    return a;
}

// one client frame: FIN set, masked with `mask` (RFC 6455 §5.3: every client frame is masked)
inline std::vector<std::uint8_t> clientFrame (Opcode op, const std::uint8_t* data, std::size_t size, std::array<std::uint8_t, 4> mask)
{
    std::vector<std::uint8_t> f;
    f.reserve (size + 14);
    f.push_back ((std::uint8_t) (0x80 | op));
    if (size < 126)
        f.push_back ((std::uint8_t) (0x80 | size));
    else if (size <= 0xFFFF)
    {
        f.push_back (0x80 | 126);
        f.push_back ((std::uint8_t) (size >> 8));
        f.push_back ((std::uint8_t) size);
    }
    else
    {
        f.push_back (0x80 | 127);
        for (int i = 7; i >= 0; --i)
            f.push_back ((std::uint8_t) ((std::uint64_t) size >> (i * 8)));
    }
    f.insert (f.end(), mask.begin(), mask.end());
    for (std::size_t i = 0; i < size; ++i)
        f.push_back ((std::uint8_t) (data[i] ^ mask[i & 3]));
    return f;
}

struct Frame
{
    Opcode op = continuation;
    bool fin = true;
    std::vector<std::uint8_t> payload;
};

// the server's frames from the bytes as they arrive, in any pieces
class Decoder
{
public:
    explicit Decoder (std::size_t maxPayload = 64u << 20) : limit (maxPayload) {}

    void feed (const std::uint8_t* data, std::size_t size) { buffer.insert (buffer.end(), data, data + size); }

    // the next whole frame, if one has arrived; `bad` once the stream breaks the protocol (the link has to close: 1002)
    std::optional<Frame> next()
    {
        if (bad)
            return std::nullopt;
        const auto n = buffer.size() - start;
        if (n < 2)
            return std::nullopt;
        const auto* p = buffer.data() + start;
        const bool fin = (p[0] & 0x80) != 0;
        const auto op = (std::uint8_t) (p[0] & 0x0F);
        const bool masked = (p[1] & 0x80) != 0;
        std::uint64_t size = p[1] & 0x7F;
        std::size_t head = 2;
        if ((p[0] & 0x70) != 0 || (op > 2 && op < 8) || op > 10)
            return fail();
        if (size == 126)
        {
            if (n < 4)
                return std::nullopt;
            size = (std::uint64_t) p[2] << 8 | p[3];
            head = 4;
        }
        else if (size == 127)
        {
            if (n < 10)
                return std::nullopt;
            size = 0;
            for (int i = 0; i < 8; ++i)
                size = size << 8 | p[2 + i];
            head = 10;
        }
        if (op >= 8 && (size > 125 || ! fin))
            return fail(); // (control frames: short and whole, §5.5)
        if (size > limit)
        {
            big = true;
            return fail();
        }
        const std::size_t maskAt = head;
        if (masked)
            head += 4;
        if (n < head + size)
            return std::nullopt;
        Frame f;
        f.op = (Opcode) op;
        f.fin = fin;
        f.payload.assign (p + head, p + head + size);
        if (masked)
            for (std::size_t i = 0; i < f.payload.size(); ++i)
                f.payload[i] ^= p[maskAt + (i & 3)];
        start += head + (std::size_t) size;
        if (start > 65536 && start * 2 > buffer.size())
        {
            buffer.erase (buffer.begin(), buffer.begin() + (long) start);
            start = 0;
        }
        return f;
    }

    bool broken() const { return bad; }
    bool tooBig() const { return big; }                          // (broken by a frame over the limit: close 1009)
    std::size_t buffered() const { return buffer.size() - start; } // (bytes held: at most one frame and its header)

private:
    std::optional<Frame> fail()
    {
        bad = true;
        return std::nullopt;
    }
    std::vector<std::uint8_t> buffer;
    std::size_t start = 0, limit;
    bool bad = false, big = false;
};
} // namespace lynx::wsframes
