// Round 190zz-C (B10 remote / collaboration): the OSC endpoint's rules (core/RemoteOsc.h: strict parser, limits, a fuzz
// of random and mutated packets, write -> read round trips, the address map, feedback, the device gate), the phone
// remote's rules (core/RemoteWeb.h: request heads, Host / Origin, pairing and lock-out, commands), the live chat's kept
// history and presence cues (core/LiveChatLog.h) and the support window's thank-you state (core/SupportNote.h).
// The UDP / HTTP endpoints themselves are checked end to end by --round190zzctest (src/Round190zzCCheck.inc).

#include "core/LiveChatLog.h"
#include "core/RemoteOsc.h"
#include "core/RemoteWeb.h"
#include "core/SupportNote.h"

namespace remote190zzc
{
inline std::vector<std::uint8_t> bundle (const std::vector<std::vector<std::uint8_t>>& elements)
{
    std::vector<std::uint8_t> b { '#', 'b', 'u', 'n', 'd', 'l', 'e', 0, 0, 0, 0, 0, 0, 0, 0, 1 };
    for (const auto& e : elements)
    {
        lynx::osc::detail::put32 (b, (std::uint32_t) e.size());
        b.insert (b.end(), e.begin(), e.end());
    }
    return b;
}
inline lynx::osc::Message msg (std::string address, std::vector<lynx::osc::Arg> args = {}) { return { std::move (address), std::move (args) }; }
} // namespace remote190zzc

TEST (remote190zzc_osc_round_trip_every_type)
{
    using namespace lynx::osc;
    Message m { "/lynx/mixer/3/volume", {} };
    m.args.push_back (floatArg (0.75));
    m.args.push_back (intArg (-42));
    m.args.push_back (stringArg ("Drums"));
    Arg d; d.type = 'd'; d.f = 1.0 / 3.0; m.args.push_back (d);
    Arg h; h.type = 'h'; h.i = -1234567890123LL; m.args.push_back (h);
    for (const char t : { 'T', 'F', 'N', 'I' }) { Arg a; a.type = t; m.args.push_back (a); }
    const auto bytes = writeMessage (m);
    CHECK (bytes.size() % 4 == 0);
    std::vector<Message> out;
    CHECK (parsePacket (bytes.data(), bytes.size(), out));
    CHECK (out.size() == 1);
    CHECK (out[0].address == m.address && out[0].args.size() == m.args.size());
    CHECK (out[0].args[0].f == 0.75 && out[0].args[1].i == -42 && out[0].args[2].s == "Drums");
    CHECK (out[0].args[3].f == 1.0 / 3.0 && out[0].args[4].i == -1234567890123LL);
    CHECK (out[0].args[5].type == 'T' && out[0].args[8].type == 'I');
    // a message without a type tag string (OSC 1.0 senders before it): no arguments
    std::vector<std::uint8_t> bare;
    detail::putString (bare, "/lynx/play");
    CHECK (parsePacket (bare.data(), bare.size(), out) && out.size() == 1 && out[0].args.empty());
    // bundles (nested), all their messages in order
    const auto inner = remote190zzc::bundle ({ writeMessage (remote190zzc::msg ("/lynx/stop")) });
    const auto outer = remote190zzc::bundle ({ writeMessage (remote190zzc::msg ("/lynx/play")), inner });
    CHECK (parsePacket (outer.data(), outer.size(), out) && out.size() == 2 && out[0].address == "/lynx/play" && out[1].address == "/lynx/stop");
}

TEST (remote190zzc_osc_refuses_malformed_and_oversize)
{
    using namespace lynx::osc;
    std::vector<Message> out;
    const auto good = writeMessage (remote190zzc::msg ("/lynx/tempo", { floatArg (120) }));
    // every truncation of a good packet is refused (never read past the end), except the one that ends right after the
    // address: that is a message without a type tag string (no arguments), as OSC 1.0 senders before it send
    for (std::size_t n = 0; n < good.size(); ++n)
    {
        const bool ok = parsePacket (good.data(), n, out);
        CHECK (ok ? (n == 12 && out.size() == 1 && out[0].args.empty()) : out.empty());
    }
    // a byte after the arguments, a size not a multiple of 4, a bigger packet than the limit
    auto longer = good;
    longer.insert (longer.end(), { 0, 0, 0, 1 });
    CHECK (! parsePacket (longer.data(), longer.size(), out));
    std::vector<std::uint8_t> big (maxPacket + 4, 0);
    big[0] = '/';
    CHECK (! parsePacket (big.data(), big.size(), out));
    // patterns, spaces and a missing '/' in the address; unknown types and arrays
    for (const char* a : { "/lynx/*/volume", "/lynx/mix er", "lynx/play", "/", "/lynx/[1]" })
    {
        const auto b = writeMessage (remote190zzc::msg (a));
        CHECK (! parsePacket (b.data(), b.size(), out));
    }
    for (const char* tags : { ",x", ",[f]", "nocomma" })
    {
        std::vector<std::uint8_t> b;
        detail::putString (b, "/lynx/play");
        detail::putString (b, tags);
        CHECK (! parsePacket (b.data(), b.size(), out));
    }
    // a string argument without its terminating zero within the packet; a blob longer than the packet
    {
        std::vector<std::uint8_t> b;
        detail::putString (b, "/lynx/x");
        detail::putString (b, ",s");
        b.insert (b.end(), { 'a', 'b', 'c', 'd' });
        CHECK (! parsePacket (b.data(), b.size(), out));
        std::vector<std::uint8_t> blob;
        detail::putString (blob, "/lynx/x");
        detail::putString (blob, ",b");
        detail::put32 (blob, 1000);
        CHECK (! parsePacket (blob.data(), blob.size(), out));
    }
    // bundles: too deep, an element size past the end, a zero-size element, more messages than the limit
    {
        auto nested = writeMessage (remote190zzc::msg ("/lynx/play"));
        for (int d = 0; d < maxDepth; ++d)
            nested = remote190zzc::bundle ({ nested });
        CHECK (parsePacket (nested.data(), nested.size(), out));
        nested = remote190zzc::bundle ({ nested });
        CHECK (! parsePacket (nested.data(), nested.size(), out));
        auto b = remote190zzc::bundle ({ writeMessage (remote190zzc::msg ("/lynx/play")) });
        b[19] = 200; // (the element's size)
        CHECK (! parsePacket (b.data(), b.size(), out));
        auto z = remote190zzc::bundle ({});
        detail::put32 (z, 0);
        CHECK (! parsePacket (z.data(), z.size(), out));
        std::vector<std::vector<std::uint8_t>> many (maxMessages + 1, writeMessage (remote190zzc::msg ("/a")));
        const auto m = remote190zzc::bundle (many);
        CHECK (m.size() <= maxPacket);
        CHECK (! parsePacket (m.data(), m.size(), out) && out.empty());
    }
    // too many arguments
    {
        Message m { "/lynx/x", {} };
        for (std::size_t k = 0; k <= maxArgs; ++k)
            m.args.push_back (intArg ((int) k));
        const auto b = writeMessage (m);
        CHECK (! parsePacket (b.data(), b.size(), out));
    }
}

TEST (remote190zzc_osc_fuzz_never_reads_past_the_packet)
{
    // random packets, and random bytes flipped in good ones: the parser answers (true or false) without reading outside
    // the buffer (the buffer is exactly the packet: ASan / valgrind runs of the suite catch a read past it)
    using namespace lynx::osc;
    std::uint32_t seed = 190;
    const auto next = [&seed] { seed = seed * 1664525u + 1013904223u; return seed; };
    std::vector<std::vector<std::uint8_t>> seeds {
        writeMessage (remote190zzc::msg ("/lynx/mixer/1/volume", { floatArg (0.5) })),
        writeMessage (remote190zzc::msg ("/lynx/selected/name", { stringArg ("Kick"), intArg (3) })),
        remote190zzc::bundle ({ writeMessage (remote190zzc::msg ("/lynx/play")), writeMessage (remote190zzc::msg ("/lynx/tempo", { floatArg (128) })) }) };
    int accepted = 0;
    std::vector<Message> out;
    for (int i = 0; i < 20000; ++i)
    {
        std::vector<std::uint8_t> p;
        if (i % 2 == 0)
        {
            p.resize (4 * (1 + next() % 40));
            for (auto& b : p)
                b = (std::uint8_t) next();
            if (i % 4 == 0)
                p[0] = '/';
        }
        else
        {
            p = seeds[(std::size_t) i % seeds.size()];
            for (int k = 0, n = 1 + (int) (next() % 4); k < n; ++k)
                p[next() % p.size()] = (std::uint8_t) next();
        }
        std::unique_ptr<std::uint8_t[]> exact (new std::uint8_t[p.size()]);
        std::memcpy (exact.get(), p.data(), p.size());
        if (parsePacket (exact.get(), p.size(), out))
        {
            ++accepted;
            CHECK (! out.empty() && out.size() <= maxMessages);
            for (const auto& m : out)
                CHECK (detail::plainAddress (m.address) && m.args.size() <= maxArgs);
            for (const auto& m : out) // (whatever parses must decode safely too)
                (void) decode (m);
        }
        else
            CHECK (out.empty());
    }
    CHECK (accepted > 0);
}

TEST (remote190zzc_osc_address_map)
{
    using namespace lynx::osc;
    const auto dec = [] (const char* a, std::vector<Arg> args = {}) { return decode ({ a, std::move (args) }); };
    CHECK (dec ("/lynx/play")->op == Op::play);
    CHECK (dec ("/lynx/play", { floatArg (1) })->op == Op::play);
    CHECK (! dec ("/lynx/play", { floatArg (0) })); // (the button's release)
    CHECK (dec ("/lynx/stop", { intArg (1) })->op == Op::stop);
    CHECK (dec ("/lynx/tempo", { floatArg (140) })->value == 140.0);
    CHECK (! dec ("/lynx/tempo", { floatArg (-3) }) && ! dec ("/lynx/tempo") && ! dec ("/lynx/tempo", { stringArg ("x") }));
    CHECK (dec ("/lynx/tempo/up")->op == Op::tempoUp);
    {
        const auto c = dec ("/lynx/mixer/0/volume", { floatArg (1.7) });
        CHECK (c && c->op == Op::mixerVolume && c->index == 0 && c->value == 1.0); // (clamped)
    }
    CHECK (dec ("/lynx/mixer/12/pan", { floatArg (0.25) })->index == 12);
    CHECK (dec ("/lynx/mixer/2/mute")->toggle);
    CHECK (dec ("/lynx/mixer/2/solo", { floatArg (1) })->value == 1.0);
    CHECK (dec ("/lynx/channel/1/volume", { floatArg (0.5) })->index == 0); // (channels 1-based)
    CHECK (! dec ("/lynx/channel/0/volume", { floatArg (0.5) }) && ! dec ("/lynx/channel/1/solo"));
    CHECK (! dec ("/lynx/mixer/x/volume", { floatArg (0.5) }) && ! dec ("/lynx/mixer/99999/volume", { floatArg (0.5) }) && ! dec ("/lynx/mixer/-1/volume", { floatArg (0.5) }));
    CHECK (dec ("/lynx/selected/param/3", { floatArg (0.2) })->index == 2);
    CHECK (dec ("/lynx/selected/next")->op == Op::selectNext);
    CHECK (! dec ("/other/play") && ! dec ("/lynx") && ! dec ("/lynx/mixer/1/volume", { floatArg (std::nan ("")) }));
    // a fader's burst: the last value of each control wins, the order of everything else stays
    std::vector<Command> burst;
    for (int k = 0; k < 10; ++k)
        burst.push_back (*dec ("/lynx/mixer/1/volume", { floatArg (k / 10.0) }));
    burst.push_back (*dec ("/lynx/play"));
    burst.push_back (*dec ("/lynx/mixer/2/volume", { floatArg (0.3) }));
    burst.push_back (*dec ("/lynx/mixer/1/volume", { floatArg (0.95) }));
    const auto c = coalesce (burst);
    CHECK (c.size() == 3 && c[0].op == Op::mixerVolume && c[0].value == 0.95 && c[1].op == Op::play && c[2].index == 2);
}

TEST (remote190zzc_osc_feedback_and_gate)
{
    using namespace lynx::osc;
    State a;
    a.bpm = 120;
    a.mixer = { { 0.8f, 0.5f, false, false, "Master" }, { 0.5f, 0.5f, false, false, "Drums" } };
    const auto all = feedback (nullptr, a);
    CHECK (all.size() == 3 + 2 * 5 + 4);
    auto b = a;
    CHECK (feedback (&a, b).empty());
    b.mixer[1].volume = 0.6f;
    b.playing = true;
    const auto diff = feedback (&a, b);
    CHECK (diff.size() == 2 && diff[0].address == "/lynx/playing" && diff[1].address == "/lynx/mixer/1/volume");
    for (const auto& m : all) // (every feedback message is a valid packet)
    {
        const auto bytes = writeMessage (m);
        std::vector<Message> out;
        CHECK (parsePacket (bytes.data(), bytes.size(), out) && out[0] == m);
    }

    Gate g;
    CHECK (g.admit ("192.168.0.20", 1000.0, 1) == Gate::Verdict::waiting);
    CHECK (g.waitingDevices (1000.0).size() == 1 && g.waitingDevices (1000.0)[0].packets == 1);
    CHECK (g.admit ("192.168.0.20", 2000.0, 1) == Gate::Verdict::waiting && g.waitingDevices (2000.0)[0].packets == 2);
    CHECK (g.waitingDevices (2000.0 + Gate::waitingForgetMs).empty()); // (forgotten after 10 minutes)
    for (int k = 0; k < 20; ++k)
        g.admit ("10.0.0." + std::to_string (k), 3000.0, 1);
    CHECK (g.waitingDevices (3000.0).size() == Gate::maxWaiting);
    CHECK (g.allow ("192.168.0.20"));
    CHECK (g.admit ("192.168.0.20", 4000.0, 1) == Gate::Verdict::accept);
    CHECK (g.admit ("192.168.0.20", 4000.0, (std::size_t) Gate::burst) == Gate::Verdict::limited); // (the burst is spent)
    CHECK (g.admit ("192.168.0.20", 5000.0, 300) == Gate::Verdict::accept); // (400 a second come back)
    g.forget ("192.168.0.20");
    CHECK (g.admit ("192.168.0.20", 6000.0, 1) == Gate::Verdict::waiting);

    Settings s;
    CHECK (! s.enabled && ! s.lan && ! s.web && s.port == defaultPort); // (off and on this computer only by default)
    s.enabled = s.lan = s.web = true;
    s.port = 9100;
    s.allowed = { "192.168.0.20", "::1" };
    CHECK (settingsFromText (toText (s)) == s);
    CHECK (settingsFromText ("enabled=1\nport=80\nallow=evil;rm\nallow=10.0.0.1\n").port == defaultPort);
    CHECK (settingsFromText ("allow=evil;rm\nallow=10.0.0.1\n").allowed == std::vector<std::string> { "10.0.0.1" });
    CHECK (settingsFromText ("") == Settings());
}

TEST (remote190zzc_phone_remote_rules)
{
    using namespace lynx::remoteweb;
    Request r;
    CHECK (parseHead ("GET /state HTTP/1.1\r\nHost: 192.168.0.5:8080\r\nX-Lynx-Token: abc\r\n", r));
    CHECK (r.method == "GET" && r.path == "/state" && r.host == "192.168.0.5:8080" && r.token == "abc");
    CHECK (parseHead ("POST /cmd HTTP/1.1\r\nhost: localhost:8080\r\nContent-Length: 20\r\nOrigin: http://localhost:8080\r\n", r) && r.contentLength == 20);
    CHECK (originAllowed (r));
    Request other = r;
    other.origin = "http://evil.example";
    CHECK (! originAllowed (other));
    Request bad;
    CHECK (! parseHead ("DELETE / HTTP/1.1\r\nHost: 1.2.3.4\r\n", bad));
    CHECK (! parseHead ("GET / HTTP/1.1\r\nContent-Length: 99999\r\n", bad));
    CHECK (! parseHead ("GET / HTTP/1.1\r\nTransfer-Encoding: chunked\r\n", bad));
    CHECK (! parseHead ("GET relative HTTP/1.1\r\n", bad) && ! parseHead ("GET / FTP/1\r\n", bad) && ! parseHead ("garbage", bad));
    CHECK (! parseHead (std::string (maxHead + 1, 'a'), bad));
    CHECK (hostAllowed ("192.168.0.5:8080") && hostAllowed ("127.0.0.1") && hostAllowed ("localhost:8080") && hostAllowed ("[::1]:8080"));
    CHECK (! hostAllowed ("evil.example") && ! hostAllowed ("192.168.0.5.evil.example") && ! hostAllowed ("") && ! hostAllowed ("1.2.3.4:x"));

    Pairing p ("042137");
    std::string token;
    const std::string t1 (64, 'a'), t2 (64, 'b');
    CHECK (p.pair ("000000", 0.0, t1, token) == Pairing::Result::wrong && token.empty());
    CHECK (p.pair ("042137", 1.0, t1, token) == Pairing::Result::paired && token == t1);
    CHECK (p.valid (t1, 2.0) && ! p.valid (t2, 2.0) && ! p.valid ("", 2.0));
    for (int k = 0; k < maxFailures; ++k)
        p.pair ("111111", 10.0 + k, t2, token);
    CHECK (p.pair ("042137", 20.0, t2, token) == Pairing::Result::locked); // (5 wrong in a minute: locked, even the right code)
    CHECK (p.pair ("042137", 20.0 + lockMs + 1.0, t2, token) == Pairing::Result::paired);
    CHECK (! p.valid (t1, 3.0 + tokenIdleMs + 100.0)); // (12 idle hours)
    for (int k = 0; k < 12; ++k)
        p.pair ("042137", 100.0 + k, std::string (63, 'c') + (char) ('a' + k), token);
    CHECK (p.pairedCount() <= maxTokens);
    CHECK (codeFromHex ("00000001ffff").size() == 6 && codeFromHex ("ffffffff") == "967295");

    const auto m = messageFromForm ("a=%2Flynx%2Fmixer%2F1%2Fvolume&v=0.5");
    CHECK (m && m->address == "/lynx/mixer/1/volume" && m->args.size() == 1 && m->args[0].f == 0.5);
    CHECK (messageFromForm ("a=/lynx/play") && messageFromForm ("a=/lynx/play")->args.empty());
    CHECK (! messageFromForm ("a=/lynx/play&v=1e9") && ! messageFromForm ("a=/lynx/*") && ! messageFromForm ("x=1") && ! messageFromForm ("a=/lynx/play&v=nan"));
    CHECK (decimal ("-12.5") == -12.5 && decimal ("120") == 120.0 && ! decimal ("") && ! decimal ("1.2.3") && ! decimal ("-"));

    lynx::osc::State s;
    s.bpm = 128;
    s.mixer = { { 0.8f, 0.5f, false, true, "Mas\"ter\n" } };
    const auto j = stateJson (s);
    CHECK (j.find ("\"bpm\":128.0000") != std::string::npos && j.find ("Mas\\\"ter\\u000a") != std::string::npos && j.find ("\"solo\":true") != std::string::npos);
}

TEST (remote190zzc_chat_history_and_cues)
{
    using namespace lynx::livechat;
    Log log;
    log.room = "a1B2-c_3";
    log.title = "Ana";
    log.lines = { { 1765980000000LL, "Ana", "Hi\tthere\nsecond line \\ ok", 0xFFE5484D, false }, { 1765980060000LL, "Rui", "Olá 👋", 0xFF3D9BE9, true } };
    CHECK (fromText (toText (log)) == log);
    CHECK (fromText ("not a chat\nline\t1\t2\t0\ta\tb\n") == Log());
    CHECK (fromText ("lynx-chat/1\nline\tbroken\n").lines.empty());
    Log many;
    for (std::size_t k = 0; k < keepLines + 50; ++k)
        many.lines.push_back ({ (std::int64_t) k, "n", "t" + std::to_string (k), 0, false });
    const auto kept = fromText (toText (many));
    CHECK (kept.lines.size() == keepLines && kept.lines.front().text == "t50");
    CHECK (safeRoom ("a1B2-c_3") && ! safeRoom ("../x") && ! safeRoom ("") && ! safeRoom (std::string (65, 'a')));

    std::map<std::uint32_t, std::uint32_t> reads;
    CHECK (noteSeen (reads, 2, 5) && ! noteSeen (reads, 2, 3) && reads[2] == 5); // (a late, older "seen" changes nothing)
    noteSeen (reads, 3, 4);
    noteSeen (reads, 1, 9);
    CHECK ((readers (reads, 5, 1, 1) == std::vector<std::uint32_t> { 2 })); // (line 5 by the host, seen by tag 2 only)
    CHECK ((readers (reads, 4, 9, 2) == std::vector<std::uint32_t> { 1, 3 })); // (me left out)
    CHECK (readers (reads, 0, 1, 2).empty());
}

TEST (remote190zzc_support_thank_you_state)
{
    using namespace lynx::supportnote;
    State s;
    CHECK (toText (s).find ("supported") == std::string::npos); // (an untouched state writes the same bytes as before)
    CHECK (fromText (toText (s)) == s && ! thanked (s));
    s.launches = 50;
    s.nextAt = 10;
    CHECK (countStart (s, false)); // (due)
    donated (s, 1765980000000LL);
    CHECK (thanked (s) && fromText (toText (s)) == s && fromText (toText (s)).supportedAt == 1765980000000LL);
    CHECK (! countStart (s, false)); // (the start-up note no longer shows once they opened the donation page)
    CHECK (fromText ("launches=3\nsupported=abc\n").supportedAt == 0);
}
