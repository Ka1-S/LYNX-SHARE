// Round 190xf (0.1.35 audit W6, domain I): live sessions — forward secrecy (per-connection X25519 channels), the
// admission check (what a peer not let in may send, before any JSON), commit delivery / order / gaps, the host's replay
// log trim, chat cleaning. The network side (chat over a real relay, reconnects, a relay restart) is checked by
// LYNX --live190xftest and scripts/live-soak-gate.sh.
#include "engine/LiveAdmission.h"

TEST (collab190xf_forward_secret_channel_keys)
{
    using namespace lynx::livecrypto;
    const Invite invite { "2syq75e66t", newSecret() };
    const auto keys = derive (invite);
    Ephemeral guest, host;
    newEphemeral (guest);
    newEphemeral (host);
    CHECK (guest.pub != host.pub && guest.pub != PublicKey {});
    ChannelKeys g, h;
    CHECK (channelKeys (guest, host.pub, keys.key, invite.room, guest.pub, host.pub, g));
    CHECK (channelKeys (host, guest.pub, keys.key, invite.room, guest.pub, host.pub, h));
    // both sides make the same two keys; the two directions differ; neither is the session key
    CHECK (g.hostToGuest == h.hostToGuest && g.guestToHost == h.guestToHost);
    CHECK (g.hostToGuest != g.guestToHost && g.hostToGuest != keys.key && g.guestToHost != keys.key);
    // another connection (new key pairs) gets other keys: the session key alone cannot make them
    Ephemeral guest2;
    newEphemeral (guest2);
    ChannelKeys g2;
    CHECK (channelKeys (guest2, host.pub, keys.key, invite.room, guest2.pub, host.pub, g2) && g2.hostToGuest != g.hostToGuest);
    // bound to the session key and the room: the same halves under another code or room give other keys
    auto otherInvite = invite;
    otherInvite.secret[0] = otherInvite.secret[0] == 'a' ? 'b' : 'a';
    ChannelKeys o1, o2;
    CHECK (channelKeys (guest, host.pub, derive (otherInvite).key, invite.room, guest.pub, host.pub, o1) && o1.hostToGuest != g.hostToGuest);
    CHECK (channelKeys (guest, host.pub, keys.key, "aaaaaaaaaa", guest.pub, host.pub, o2) && o2.hostToGuest != g.hostToGuest);
    // a weak half (an all-zero point, or another low-order point) is refused
    ChannelKeys weak;
    CHECK (! channelKeys (guest, PublicKey {}, keys.key, invite.room, guest.pub, PublicKey {}, weak));
    PublicKey one {};
    one[0] = 1; // (u = 1: a point of order 4, which a clamped scalar sends to zero)
    CHECK (! channelKeys (guest, one, keys.key, invite.room, guest.pub, one, weak));
    // the host signs its half with its identity; a changed half, room or key does not check
    const auto seed = newSeed();
    const auto id = publicKeyOf (seed);
    const auto sig = signExchange (seed, invite.room, guest.pub, host.pub);
    CHECK (checkExchange (id, invite.room, guest.pub, host.pub, sig));
    CHECK (! checkExchange (id, invite.room, guest2.pub, host.pub, sig));
    CHECK (! checkExchange (id, invite.room, guest.pub, guest2.pub, sig));
    CHECK (! checkExchange (id, "aaaaaaaaaa", guest.pub, host.pub, sig));
    CHECK (! checkExchange (publicKeyOf (newSeed()), invite.room, guest.pub, host.pub, sig));
    // the identity proof of a seek ("host") is no exchange signature and the other way round (separate domains)
    CHECK (! checkHost (id, invite.room, toHex (guest.pub), sig));
}

TEST (collab190xf_channel_frames_are_apart)
{
    using namespace lynx::livecrypto;
    const Invite invite { "2syq75e66t", newSecret() };
    const auto keys = derive (invite);
    Ephemeral guest, host;
    newEphemeral (guest);
    newEphemeral (host);
    ChannelKeys k;
    CHECK (channelKeys (guest, host.pub, keys.key, invite.room, guest.pub, host.pub, k));
    Sealer hostOut (k.hostToGuest, channelFrames), guestOut (k.guestToHost, channelFrames), session (keys.key);
    Opener guestIn (k.hostToGuest, channelFrames), hostIn (k.guestToHost, channelFrames), sessionIn (keys.key);
    const std::vector<std::uint8_t> m { 'J', '{', '}' };
    const auto down = hostOut.seal (m), up = guestOut.seal (m), plain = session.seal (m);
    CHECK (Opener::versionOf (down) == channelFrames && Opener::versionOf (plain) == sessionFrames && Opener::versionOf ({ 1, 2, 3 }) == 0);
    CHECK (guestIn.open (down) && hostIn.open (up));
    // a frame sent back to its sender (the relay reflecting it) does not open there; the session key opens no channel
    // frame and a channel opens no session frame
    CHECK (! hostIn.open (down) && ! guestIn.open (up));
    CHECK (! sessionIn.open (hostOut.seal (m)) && ! guestIn.open (session.seal (m)));
    // the same key under the other version byte is refused too (the associated data differs)
    Opener sameKeyV1 (k.hostToGuest);
    auto relabelled = hostOut.seal (m);
    relabelled[1] = sessionFrames;
    CHECK (! sameKeyV1.open (relabelled) && ! sameKeyV1.open (hostOut.seal (m)));
    // the replay window holds on channels as on the session key
    const auto once = hostOut.seal (m);
    CHECK (guestIn.open (once) && ! guestIn.open (once));
}

TEST (collab190xf_admission_shapes)
{
    using namespace lynx::liveadmission;
    auto frame = [] (char kind, const std::string& body) {
        std::vector<std::uint8_t> v { (std::uint8_t) kind };
        v.insert (v.end(), body.begin(), body.end());
        return v;
    };
    const auto hello = frame ('J', "{\"t\":\"hello\",\"name\":\"Ana\",\"protocol\":4,\"kx\":\"" + std::string (64, 'a') + "\"}");
    CHECK (controlShape (hello.data(), hello.size()));
    // gzip, media, packs, anything but 'J': never from a peer not let in
    for (const char kind : { 'Z', 'M', 'F', 'X' })
    {
        const auto f = frame (kind, "{\"t\":\"hello\"}");
        CHECK (! controlShape (f.data(), f.size()));
    }
    // too big, too deep, not UTF-8, empty
    const auto big = frame ('J', "{\"t\":\"hello\",\"name\":\"" + std::string (controlBytes, 'x') + "\"}");
    const auto deep = frame ('J', std::string (9, '[') + std::string (9, ']'));
    const auto shallow = frame ('J', std::string (8, '[') + std::string (8, ']'));
    const auto bad = frame ('J', "{\"t\":\"hello\",\"name\":\"\xC1\x81\"}");
    CHECK (! controlShape (big.data(), big.size()) && ! controlShape (deep.data(), deep.size()) && controlShape (shallow.data(), shallow.size()));
    CHECK (! controlShape (bad.data(), bad.size()) && ! controlShape (nullptr, 0) && ! controlShape (frame ('J', "").data(), 1));
    const auto deepAttack = frame ('J', std::string (20000, '['));
    CHECK (! controlShape (deepAttack.data(), deepAttack.size()));
    // which kinds: to the host a knock, a returning guest, a goodbye; to a guest the host's exchange / proof / back / deny
    for (const auto* t : { "hello", "seek", "resume", "bye" })
        CHECK (controlKind (true, t) && ! controlKind (false, t));
    for (const auto* t : { "kx", "host", "back", "deny" })
        CHECK (controlKind (false, t) && ! controlKind (true, t));
    for (const auto* t : { "commit", "propose", "snapshot", "chat", "want", "presence", "end", "removed", "rekey", "" })
        CHECK (! controlKind (true, t) && ! controlKind (false, t));
    // the relay's own text frames: small and flat
    CHECK (relayShape ("{\"type\":\"welcome\",\"peer\":2,\"peers\":[1,2],\"maxPeers\":4}"));
    CHECK (! relayShape ("{\"type\":\"welcome\",\"x\":[[[[[1]]]]]}") && ! relayShape (std::string (controlBytes + 1, ' ')));
    CHECK (! relayShape ("{\"type\":\"welcome\",\"name\":\"\xC1\x81\"}"));
}

TEST (collab190xf_commits_arrive_in_order_once)
{
    using namespace lynx;
    auto song = live169bSong();
    parts::invite (song, "Host", "Ana", 0xFF3D9BE9u, false);
    live::Authority authority (song, {});
    live::Replica guest (song, 0, 2, {});
    auto working = song;
    working.session.me = 2;
    std::vector<live::Commit> commits;
    for (int i = 0; i < 6; ++i)
    {
        auto edited = authority.confirmed();
        edited.bpm = 100.0 + i;
        live::Proposal p;
        p.seq = (std::uint32_t) i + 1;
        p.baseRev = authority.revision();
        p.patch = live::diff (authority.confirmed(), edited);
        commits.push_back (authority.propose (1, p));
    }
    CHECK (authority.revision() == 6);
    // in order: each moves the replica one revision
    {
        auto first = guest.onCommit (commits[0], working);
        CHECK (! first.gap && guest.revision() == 1);
        if (first.working)
            working = *first.working;
    }
    // the same commit again (a duplicate on the way): nothing changes
    CHECK (! guest.onCommit (commits[0], working).gap && guest.revision() == 1);
    // one missing (2 skipped): the replica says so (the manager asks for a fresh snapshot) and does not apply it
    const auto u = guest.onCommit (commits[2], working);
    CHECK (u.gap && guest.revision() == 1);
    // the replay after a reconnect: the host gives exactly the commits after the replica's revision, oldest first
    const auto missed = authority.since (guest.revision(), authority.epoch());
    CHECK (missed && missed->size() == 5 && missed->front().rev == 2 && missed->back().rev == 6);
    for (const auto& c : *missed)
        if (auto w = guest.onCommit (c, working).working)
            working = *w;
    CHECK (guest.revision() == 6 && guest.confirmed().bpm == 105.0 && working.bpm == 105.0);
    CHECK (authority.since (6, authority.epoch()) && authority.since (6, authority.epoch())->empty());
    // another epoch (a host that restarted) or a revision it never made: a snapshot instead
    CHECK (! authority.since (2, authority.epoch() + 1) && ! authority.since (99));
}

TEST (collab190xf_replay_log_is_trimmed)
{
    using namespace lynx;
    auto song = live169bSong();
    live::Authority authority (song, {});
    const auto first = live::replayLimit + 10;
    for (std::size_t i = 0; i < first; ++i)
    {
        auto edited = authority.confirmed();
        edited.bpm = 60.0 + (double) (i % 100) + 0.5 * (double) (i % 2);
        live::Proposal p;
        p.seq = (std::uint32_t) i + 1;
        p.baseRev = authority.revision();
        p.patch = live::diff (authority.confirmed(), edited);
        authority.propose (1, p);
    }
    CHECK (authority.revision() == first);
    // the oldest are gone: a peer that far behind needs a snapshot; one inside the kept window gets its replay
    CHECK (! authority.since (5));
    const auto recent = authority.since (first - 100);
    CHECK (recent && recent->size() == 100 && recent->front().rev == first - 99);
    // (round 190xf) what the log keeps is bounded in bytes too, not only in count
    CHECK (authority.replayBytes() <= live::replayBytesLimit);
}

TEST (collab190xf_chat_lines_are_cleaned)
{
    using namespace lynx::live;
    CHECK (cleanChat ("  hello\r\n") == "hello");
    CHECK (cleanChat ("a\tb\x01" "c\x7f" "d") == "a b cd");
    CHECK (cleanChat ("\n\n \t") == "");
    CHECK (cleanChat ("two\nlines") == "two\nlines");
    // long lines stop at the limit, never inside a UTF-8 character
    std::string euro;
    for (int i = 0; i < 400; ++i)
        euro += "\xe2\x82\xac";
    const auto cut = cleanChat (euro);
    CHECK (cut.size() <= chatMaxBytes && cut.size() % 3 == 0 && lynx::remote_json::canonicalUtf8 (cut));
    CHECK (chatKeep == 300);
}
