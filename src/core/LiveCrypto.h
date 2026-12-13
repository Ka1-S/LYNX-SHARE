#pragma once

// Online Sessions, phase 2 (docs/design/ONLINE_SESSIONS.md §6.4 as built in round 169b): the invite code and the
// end-to-end encryption of a live session.
//
// The invite code LYNX-ABCDE-FGHIJ-KLMN-OPQR-STUV-WXYZ is the relay room (10 characters the relay chose) and an 80-bit
// secret the host's LYNX SHARE made (16 characters, never sent to any server). Argon2id (Monocypher, fixed salt) turns the
// secret into two values with different BLAKE2b domains: the session key (bound to the room too; XChaCha20-Poly1305, every frame) and the relay
// room token (what the relay checks before it lets a peer into the room). The relay sees the token, never the key, and
// cannot get one from the other. Every frame carries the sender's random id and a counter: a frame replayed by anyone
// on the way is dropped.

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace lynx::livecrypto
{
struct Invite
{
    std::string room;   // 10 characters a-z 2-7 (the relay's room id)
    std::string secret; // 16 characters a-z 2-7 (80 bits)
};
std::string newSecret();
std::string formatCode (const Invite& invite);                // "LYNX-ABCDE-FGHIJ-KLMN-OPQR-STUV-WXYZ"
std::optional<Invite> parseCode (const std::string& text);   // spaces, dashes, case, a pasted link: forgiven

struct Keys
{
    std::array<std::uint8_t, 32> key {};
    std::string relayToken; // 64 hex digits
};
Keys derive (const Invite& invite);

void randomBytes (std::uint8_t* out, std::size_t size);

// One computer's sending side: frames sealed with the session key, numbered.
// `frameVersion`: 1 = sealed with the invite code's session key; 2 = with one host <-> guest channel's key (round 190xf,
// forward secrecy, below). The version byte and the associated data differ, so one kind is never taken for the other.
constexpr std::uint8_t sessionFrames = 1, channelFrames = 2;
class Sealer
{
public:
    explicit Sealer (const std::array<std::uint8_t, 32>& key, std::uint8_t frameVersion = sessionFrames);
    ~Sealer();
    Sealer (const Sealer&) = delete;
    Sealer& operator= (const Sealer&) = delete;
    std::vector<std::uint8_t> seal (const std::vector<std::uint8_t>& plain);
    std::uint64_t id() const noexcept { return sender; }

private:
    std::array<std::uint8_t, 32> key;
    std::uint8_t ver = sessionFrames;
    std::uint64_t sender = 0, counter = 0;
};

// The receiving side: a frame that was changed, made with another key or seen before is refused.
class Opener
{
public:
    explicit Opener (const std::array<std::uint8_t, 32>& key, std::uint8_t frameVersion = sessionFrames);
    ~Opener();
    Opener (const Opener&) = delete;
    Opener& operator= (const Opener&) = delete;
    std::optional<std::vector<std::uint8_t>> open (const std::vector<std::uint8_t>& frame, std::uint64_t* sender = nullptr);
    // the frame's version byte (0 when it is no sealed frame at all): which key to try, before any work
    static std::uint8_t versionOf (const std::vector<std::uint8_t>& frame) noexcept;

    // Round 190oh: a frame is a replay when its sender's counter was seen before. Each sender has the highest counter
    // seen and a window of the 64 below it (IPsec's anti-replay window): a frame that arrives a little out of order (a
    // future sender that lets the song's changes overtake media pieces it sealed earlier) is still taken once;
    // anything older than the window, or seen, is dropped. Senders past `maxSenders` (old connections) are forgotten,
    // the oldest first.
    static constexpr std::size_t maxSenders = 256;

private:
    struct Seen
    {
        std::uint64_t last = 0;   // highest counter
        std::uint64_t window = 0; // bit k: counter last - 1 - k was seen
        std::uint64_t order = 0;  // when this sender was first seen
    };
    std::array<std::uint8_t, 32> key;
    std::uint8_t ver = sessionFrames;
    std::map<std::uint64_t, Seen> senders;
    std::uint64_t sendersSeen = 0;
    bool fresh (Seen& s, std::uint64_t counter) noexcept;
};

// The host's identity in a session (round 169j): when a host comes back after a drop or a restart, the guests check it
// is the same host — anyone with the invite code has the session key, so the key alone cannot tell. The host keeps a
// random seed (in its journal); its Ed25519 public key travels in the snapshot; a returning host signs the room and a
// nonce the guest chose.
using Seed = std::array<std::uint8_t, 32>;
using PublicKey = std::array<std::uint8_t, 32>;
using Signature = std::array<std::uint8_t, 64>;
Seed newSeed();
PublicKey publicKeyOf (const Seed& seed);
Signature signHost (const Seed& seed, const std::string& room, const std::string& nonce);
bool checkHost (const PublicKey& key, const std::string& room, const std::string& nonce, const Signature& signature);

// --- forward secrecy (round 190xf) -----------------------------------------------------------------------------------
// The invite code's key is the same for the whole session, so whoever records the relay's traffic and later learns the
// code (it travels in chats and e-mails) could read everything. Now the host and each guest agree on keys of their own
// for every connection: both make a fresh X25519 key pair, swap the public halves inside frames sealed with the
// session key, and derive two channel keys (one per direction) from the X25519 secret, bound to the session key, the
// room and both public keys. The secret halves are wiped as soon as the keys exist, and the channel keys when the
// connection ends: a recording plus the invite code reads nothing of what went through a channel. The host signs its
// half with its identity (Ed25519, see above), so a guest coming back checks it talks to the same host.
struct Ephemeral
{
    std::array<std::uint8_t, 32> secret {}, pub {};
    Ephemeral() = default;
    Ephemeral (const Ephemeral&) = delete;
    Ephemeral& operator= (const Ephemeral&) = delete;
    ~Ephemeral();
};
// a fresh key pair from the OS random generator
void newEphemeral (Ephemeral& out);
struct ChannelKeys
{
    std::array<std::uint8_t, 32> hostToGuest {}, guestToHost {};
    ~ChannelKeys();
};
// The channel's keys, the same on both sides (`mine`: this side's pair; `theirs`: the other's public key). false when
// `theirs` is a weak point (the X25519 secret is all zero): the exchange is refused.
bool channelKeys (const Ephemeral& mine, const PublicKey& theirs, const std::array<std::uint8_t, 32>& sessionKey, const std::string& room,
                  const PublicKey& guestPub, const PublicKey& hostPub, ChannelKeys& out);
// the host's signature over its half of an exchange (and the guest's half it answers)
Signature signExchange (const Seed& seed, const std::string& room, const PublicKey& guestPub, const PublicKey& hostPub);
bool checkExchange (const PublicKey& hostKey, const std::string& room, const PublicKey& guestPub, const PublicKey& hostPub, const Signature& signature);

std::string toHex (const std::uint8_t* data, std::size_t size);
template <std::size_t N>
std::string toHex (const std::array<std::uint8_t, N>& a) { return toHex (a.data(), N); }
// false when `hex` is not exactly 2 * N hex digits
bool fromHex (const std::string& hex, std::uint8_t* out, std::size_t size);
template <std::size_t N>
bool fromHex (const std::string& hex, std::array<std::uint8_t, N>& out) { return fromHex (hex, out.data(), N); }

constexpr std::size_t overhead = 2 + 24 + 16 + 16; // magic + version, nonce, MAC, sender + counter
} // namespace lynx::livecrypto
