// Round 195o: LYNX's own WebSocket pieces (core/WsFrames.h), used on Linux where libcurl has no WebSockets (Ubuntu 24.04,
// 22.04, Debian 12: live sessions could not connect there at all). The real-world check is the stock Ubuntu 24.04 row of
// .github/workflows/live-real.yml (red on 0.1.35.1); these pin the protocol details.
#include "core/WsFrames.h"

namespace
{
std::string ws195oHex (const std::array<std::uint8_t, 20>& d)
{
    static const char* x = "0123456789abcdef";
    std::string s;
    for (auto b : d)
        s += x[b >> 4], s += x[b & 15];
    return s;
}
} // namespace

TEST (ws195o_sha1_and_accept_key)
{
    using namespace lynx::wsframes;
    CHECK (ws195oHex (sha1 ("abc")) == "a9993e364706816aba3e25717850c26c9cd0d89d");
    CHECK (ws195oHex (sha1 ("")) == "da39a3ee5e6b4b0d3255bfef95601890afd80709");
    CHECK (ws195oHex (sha1 (std::string (1000, 'a'))) == "291e9a6c66994949b57ba5e650361e98fc36b1ba"); // (several blocks)
    CHECK (acceptFor ("dGhlIHNhbXBsZSBub25jZQ==") == "s3pPLMBiTxaQ9kYGzzhZRbK+xOo="); // RFC 6455 §1.3
    const std::uint8_t two[2] = { 'h', 'i' };
    CHECK (base64 (two, 2) == "aGk=" && base64 (two, 1) == "aA==");
}

TEST (ws195o_url_and_upgrade_request)
{
    using namespace lynx::wsframes;
    const auto u = parseUrl ("wss://relay.lynx-share.com/v1/rooms/abc/ws?peer=1");
    CHECK (u && u->secure && u->scheme == "https" && u->host == "relay.lynx-share.com" && u->target == "/v1/rooms/abc/ws?peer=1");
    const auto v = parseUrl ("ws://127.0.0.1:8082?x");
    CHECK (v && ! v->secure && v->host == "127.0.0.1:8082" && v->target == "/?x");
    CHECK (! parseUrl ("https://relay.lynx-share.com/") && ! parseUrl ("wss://") && ! parseUrl ("wss://a b/") && ! parseUrl ("wss://h/x\r\nEvil: 1"));
    const auto r = upgradeRequest (*u, "KEY==", { "Authorization: Bearer t", "Bad: a\r\nInjected: b" }, "LYNX");
    CHECK (r.rfind ("GET /v1/rooms/abc/ws?peer=1 HTTP/1.1\r\nHost: relay.lynx-share.com\r\n", 0) == 0);
    CHECK (r.find ("Sec-WebSocket-Key: KEY==\r\n") != std::string::npos && r.find ("Sec-WebSocket-Version: 13\r\n") != std::string::npos);
    CHECK (r.find ("Authorization: Bearer t\r\n") != std::string::npos && r.find ("Injected") == std::string::npos);
    CHECK (r.size() >= 4 && r.substr (r.size() - 4) == "\r\n\r\n");
}

TEST (ws195o_no_relay_headers_without_a_token)
{
    using namespace lynx::wsframes;
    const auto u = parseUrl ("wss://eventsub.wss.twitch.tv/ws");
    const auto plain = upgradeRequest (*u, "K==", relayHeaders (""), "LYNX");
    CHECK (plain.find ("Authorization") == std::string::npos && plain.find ("Sec-WebSocket-Protocol") == std::string::npos);
    CHECK (plain.find ("Upgrade: websocket\r\n") != std::string::npos && plain.find ("Host: eventsub.wss.twitch.tv\r\n") != std::string::npos);
    const auto relay = upgradeRequest (*u, "K==", relayHeaders ("tok"), "LYNX");
    CHECK (relay.find ("Authorization: Bearer tok\r\n") != std::string::npos && relay.find ("Sec-WebSocket-Protocol: lynx-relay.v1\r\n") != std::string::npos);
}

TEST (ws195o_upgrade_answer)
{
    using namespace lynx::wsframes;
    const std::string key = "dGhlIHNhbXBsZSBub25jZQ==";
    const std::string good = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: WebSocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n\r\n";
    CHECK (! readUpgradeAnswer (good.substr (0, 40), key)); // (not all there yet)
    const auto a = readUpgradeAnswer (good + "\x81\x02hi", key);
    CHECK (a && a->accepted && a->status == 101 && a->headerEnd == good.size());
    const auto wrong = readUpgradeAnswer ("HTTP/1.1 101 OK\r\nUpgrade: websocket\r\nSec-WebSocket-Accept: AAAA\r\n\r\n", key);
    CHECK (wrong && ! wrong->accepted && wrong->status == 101);
    const auto refused = readUpgradeAnswer ("HTTP/1.1 401 Unauthorized\r\nContent-Length: 0\r\n\r\n", key);
    CHECK (refused && ! refused->accepted && refused->status == 401);
    const auto junk = readUpgradeAnswer ("SSH-2.0-x\r\n\r\n", key);
    CHECK (junk && ! junk->accepted && junk->status == 0);
    CHECK (readUpgradeAnswer (std::string (17000, 'x'), key)->status == 0); // (endless headers end it)
}

TEST (ws195o_frames_both_ways)
{
    using namespace lynx::wsframes;
    const std::array<std::uint8_t, 4> mask { 1, 2, 3, 4 };
    for (std::size_t size : { (std::size_t) 0, (std::size_t) 5, (std::size_t) 125, (std::size_t) 126, (std::size_t) 65535, (std::size_t) 65536, (std::size_t) 300000 })
    {
        std::vector<std::uint8_t> data (size);
        for (std::size_t i = 0; i < size; ++i)
            data[i] = (std::uint8_t) (i * 7 + 3);
        const auto f = clientFrame (Opcode::binary, data.data(), data.size(), mask);
        CHECK (f[0] == 0x82 && (f[1] & 0x80) != 0); // FIN, binary, masked
        CHECK (f.size() == size + 4 + (size < 126 ? 2 : size <= 65535 ? 4 : 10));
        Decoder d;
        for (std::size_t at = 0; at < f.size(); at += 7777) // (in pieces, as the network gives it)
            d.feed (f.data() + at, std::min<std::size_t> (7777, f.size() - at));
        const auto got = d.next();
        CHECK (got && got->op == Opcode::binary && got->fin && got->payload == data && ! d.next());
    }
    // the server's own frames (unmasked): a fragmented text, a ping between its pieces, then a close
    std::vector<std::uint8_t> s = { 0x01, 0x03, 'a', 'b', 'c', 0x89, 0x01, 'p', 0x80, 0x02, 'd', 'e', 0x88, 0x02, 0x0F, 0xA1 };
    Decoder d;
    for (auto b : s)
        d.feed (&b, 1);
    auto f1 = d.next(), f2 = d.next(), f3 = d.next(), f4 = d.next();
    CHECK (f1 && f1->op == Opcode::text && ! f1->fin && f1->payload.size() == 3);
    CHECK (f2 && f2->op == Opcode::ping && f2->payload.size() == 1);
    CHECK (f3 && f3->op == Opcode::continuation && f3->fin && f3->payload.size() == 2);
    CHECK (f4 && f4->op == Opcode::close && f4->payload.size() == 2 && (f4->payload[0] << 8 | f4->payload[1]) == 4001);
    CHECK (! d.next() && ! d.broken());
}

TEST (ws195o_broken_streams_are_refused)
{
    using namespace lynx::wsframes;
    auto broken = [] (std::vector<std::uint8_t> bytes, std::size_t limit = 64u << 20) {
        Decoder d (limit);
        d.feed (bytes.data(), bytes.size());
        return ! d.next() && d.broken();
    };
    CHECK (broken ({ 0xC1, 0x00 }));                      // a reserved bit
    CHECK (broken ({ 0x83, 0x00 }));                      // an unknown opcode
    CHECK (broken ({ 0x09, 0x00 }));                      // a control frame in pieces
    std::vector<std::uint8_t> longPing = { 0x89, 126, 0, 200 };
    longPing.resize (204, 0);
    CHECK (broken (longPing));                            // a control frame over 125 bytes
    CHECK (broken ({ 0x82, 127, 0, 0, 0, 1, 0, 0, 0, 0 }, 1u << 20)); // more than the limit (here 1 MiB)
    {
        Decoder flood (1u << 20); // (a frame that says it is bigger than the limit is refused at its header: nothing is kept)
        const std::uint8_t head[] = { 0x82, 127, 0, 0, 0, 0, 0x7F, 0xFF, 0xFF, 0xFF };
        flood.feed (head, sizeof (head));
        CHECK (! flood.next() && flood.broken() && flood.tooBig());
        Decoder bits;
        const std::uint8_t rsv[] = { 0xC1, 0x00 };
        bits.feed (rsv, 2);
        CHECK (! bits.next() && bits.broken() && ! bits.tooBig());
    }
    {
        Decoder d (1u << 20); // (whole frames taken one after the other leave nothing behind)
        const std::array<std::uint8_t, 4> m { 9, 8, 7, 6 };
        std::vector<std::uint8_t> data (1000, 0x55);
        std::size_t taken = 0;
        for (int i = 0; i < 2000; ++i)
        {
            auto f = clientFrame (Opcode::binary, data.data(), data.size(), m);
            f[1] &= 0x7F;
            f.erase (f.begin() + 4, f.begin() + 8);
            for (std::size_t k = 4; k < f.size(); ++k)
                f[k] = 0x55;
            d.feed (f.data(), f.size());
            while (auto got = d.next())
                taken += got->payload.size();
            CHECK (d.buffered() == 0);
        }
        CHECK (taken == 2000u * 1000u);
    }
    Decoder fine;
    const std::uint8_t half[] = { 0x82, 126, 0x01 };
    fine.feed (half, 3);
    CHECK (! fine.next() && ! fine.broken()); // (only waits for the rest)
}
