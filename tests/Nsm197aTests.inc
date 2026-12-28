// Round 197a (research row 10): LYNX as an NSM client, the protocol part (core/NsmProtocol.h). The real session manager (nsmd)
// drives the real program in tests/round/nsm197a.sh.

#include "core/NsmProtocol.h"

TEST (nsm197a_url_and_codec)
{
    using namespace lynx::nsm;
    auto u = parseUrl ("osc.udp://studio:15843/");
    CHECK (u.has_value() && u->host == "studio" && u->port == 15843);
    u = parseUrl ("osc.udp://[::1]:9000/");
    CHECK (u.has_value() && u->host == "::1" && u->port == 9000);
    CHECK (! parseUrl ("osc.tcp://studio:15843/").has_value());
    CHECK (! parseUrl ("osc.udp://studio/").has_value());
    CHECK (! parseUrl ("osc.udp://studio:99999/").has_value());
    CHECK (! parseUrl ("").has_value());

    // the announce as NSM's API writes it: /nsm/server/announce s:name s:capabilities s:executable i:major i:minor i:pid
    const auto bytes = encode (announce ("LYNX", 4242));
    CHECK (bytes.size() % 4 == 0);
    const auto back = decode (bytes.data(), bytes.size());
    CHECK (back.has_value());
    CHECK (back && back->address == "/nsm/server/announce" && back->args.size() == 6);
    CHECK (back && back->text (0) == "LYNX SHARE" && back->text (1) == ":dirty:" && back->text (2) == "LYNX");
    CHECK (back && back->number (3) == 1 && back->number (4) == 1 && back->number (5) == 4242);
    // a known byte layout: "/a\0\0" ",si\0" "xy\0\0" 00 00 00 07
    const auto small = encode ({ "/a", { str ("xy"), num (7) } });
    const std::vector<std::uint8_t> expected { '/', 'a', 0, 0, ',', 's', 'i', 0, 'x', 'y', 0, 0, 0, 0, 0, 7 };
    CHECK (small == expected);
    // a path longer than the remote control's 256-byte limit still arrives
    const std::string longPath = "/home/u/NSM Sessions/" + std::string (600, 'x');
    const auto open = encode ({ "/nsm/client/open", { str (longPath), str ("LYNX SHARE"), str ("nABCD") } });
    const auto event = read (*decode (open.data(), open.size()));
    CHECK (event.kind == Event::Kind::open && event.path == longPath && event.clientId == "nABCD");
    // damaged packets are refused, never read past their end
    for (std::size_t cut = 1; cut < open.size(); ++cut)
        if (cut % 4 == 0)
        {
            const auto m = decode (open.data(), cut);
            CHECK (! m.has_value() || read (*m).kind != Event::Kind::open || read (*m).path.size() < longPath.size() + 1);
        }
    CHECK (! decode (open.data(), 3).has_value());
    CHECK (! decode (nullptr, 0).has_value());
}

TEST (nsm197a_events_and_replies)
{
    using namespace lynx::nsm;
    CHECK (read ({ "/nsm/client/save", {} }).kind == Event::Kind::save);
    CHECK (read ({ "/nsm/client/session_is_loaded", {} }).kind == Event::Kind::loaded);
    CHECK (read ({ "/nsm/client/open", { str ("relative/path"), str ("x"), str ("n1") } }).kind == Event::Kind::none);
    CHECK (read ({ "/nsm/client/open", { str ("/p") } }).kind == Event::Kind::none); // (too few arguments)
    auto e = read ({ "/reply", { str ("/nsm/server/announce"), str ("Howdy"), str ("New Session Manager"), str (":server-control:") } });
    CHECK (e.kind == Event::Kind::announced && e.text == "New Session Manager");
    e = read ({ "/error", { str ("/nsm/server/announce"), num (-4), str ("Incompatible API version") } });
    CHECK (e.kind == Event::Kind::refused);
    CHECK (read ({ "/reply", { str ("/nsm/client/save"), str ("x") } }).kind == Event::Kind::none);

    const auto r = reply ("/nsm/client/save", "Saved.");
    CHECK (r.address == "/reply" && r.text (0) == "/nsm/client/save" && r.text (1) == "Saved.");
    const auto err = error ("/nsm/client/open", errBadProject, "could not open");
    CHECK (err.address == "/error" && err.text (0) == "/nsm/client/open" && err.number (1) == -9);
    CHECK (dirty (true).address == "/nsm/client/is_dirty" && dirty (false).address == "/nsm/client/is_clean");

    CHECK (projectFile ("/home/u/NSM Sessions/song/LYNX SHARE.nABCD") == "/home/u/NSM Sessions/song/LYNX SHARE.nABCD/LYNX SHARE.nABCD.lynx");
    CHECK (projectFile ("/s/x/") == "/s/x/x.lynx");
}
