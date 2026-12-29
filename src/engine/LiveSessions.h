#pragma once

// Online Sessions, phase 2 (docs/design/ONLINE_SESSIONS.md, round 169b): a live session of this LYNX SHARE — as the
// host (the authority: core/LiveSession.h's Authority, and the room on the relay) or as a guest — over the LYNX SHARE
// relay (engine/LiveLink.h, end-to-end encrypted with the invite code's key, core/LiveCrypto.h).
//
// The wire (inside the relay's [peer] frames): [1][sealed frame] or [2][u32 id][u16 index][u16 count][part of a
// sealed frame] for the ones over 512 KiB. A sealed frame's plain text is ['J'][JSON] / ['Z'][gzip JSON] / ['M'][media
// chunk]. The JSON messages: hello / welcome / deny / snapshot / propose / commit / people / presence / want / bye /
// end / resync; round 169j adds seek / host / back / resume / resumed (reconnect, §1.5), perms, chat, transport, need /
// needs (live stand-ins) and 'F' frames (a medium as a lossless FLAC pack, engine/MediaPack.h); round 190ai adds
// shared / rbusy (P5-A1 remote plugins, engine/LiveRemotePlugins.cpp). Sample paths travel as "lynx-media:<sha256>/<name>"; a received change may only point at this
// session's media folder (sessionpack::confine), and media are only sent when the sender's own song uses them.

#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <thread>
#include <vector>

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

#include "core/LiveCrypto.h"
#include "core/LiveSession.h"
#include "core/RemotePlugins.h"
#include "engine/LiveLink.h"

namespace juce
{
class AudioPluginInstance;
}

namespace lynx
{
class AudioEngine;

class LiveSessionManager final : private juce::Timer
{
public:
    explicit LiveSessionManager (AudioEngine& engine);
    ~LiveSessionManager() override;

    enum class State
    {
        idle,
        starting,   // host: opening the room
        connecting, // the WebSocket
        knocking,   // guest: waiting for the host to accept
        loading,    // guest: the project is arriving
        live,
        reconnecting, // this computer's connection dropped: it connects again by itself (edits wait, nothing is lost)
        waitingHost,  // guest: the host's connection dropped (or its LYNX SHARE restarts): waiting for it to come back
        ended
    };

    struct Options
    {
        juce::String relay = "https://relay.lynx-share.com"; // (tests: a local relay, http://127.0.0.1:port)
        juce::String name;                    // this person's display name
        bool guestsEditEverything = false;    // host: every guest may edit everything (else his own area)
        bool autoAccept = false;              // host: people with the code join without a question (scripted runs)
        bool guestsKeepFull = false;          // host: a guest keeps a full copy at the end (the user's decision 1)
        juce::File projectFile;               // host: the open project (where guests' media go)
        juce::File folder;                    // where this session's received media go (default: the profile's cache)
        // host: the journal a restarted LYNX SHARE resumes the session from (default: the profile's
        // "Live session/journal.json"; tests: their own)
        juce::File journal;
        // guest (round 190ah): the journal a restarted LYNX SHARE comes back into the session from, as the same guest
        // (default: the profile's "Live session/guest.json")
        juce::File guestJournal;
        // host: what one guest may send before the host is asked, and what the session may move in all (§8.4)
        juce::int64 guestMediaLimit = live::guestMediaBytes, sessionMediaLimit = live::sessionMediaBytes;
        int reconnectForMs = 15 * 60 * 1000;  // how long a dropped computer keeps trying (and guests wait for the host)
        int standInDelayMs = 2000;            // live stand-ins render this long after the part's last change
        bool inlineWork = false;              // command-line runs without a message loop: stand-ins render in pump()
        // tests: whether a plugin is missing on this computer (default: the plugin host's own list)
        std::function<bool (const PluginRef&)> missing;
        // tests (round 190xf): a guest that sends no key exchange, like a copy before 0.1.35
        bool noExchange = false;
        // round 190zz-C: where kept chats go (default: chatFolder(); tests: their own)
        juce::File chatFolder;
    };

    // What a host's journal says (the start-up question "resume the session?").
    struct JournalInfo
    {
        juce::String name, code;
        juce::Time saved;
        int guests = 0;
        std::uint64_t revision = 0;
        juce::File projectFile;
    };
    static juce::File defaultJournal();
    static std::optional<JournalInfo> readJournal (const juce::File& journal);
    static void discardJournal (const juce::File& journal, const juce::String& relay); // (and closes its room)

    // A guest's journal (round 190ah): the session this LYNX SHARE was in when it closed or crashed.
    struct GuestJournalInfo
    {
        juce::String name, hostName;
        juce::Time saved;
        std::uint64_t revision = 0;
    };
    static juce::File defaultGuestJournal();
    static std::optional<GuestJournalInfo> readGuestJournal (const juce::File& journal);
    // Not going back: the journal goes, and the host is told (in the background) that this guest's place is free.
    static void discardGuestJournal (const juce::File& journal, const juce::String& relay);

    struct Person
    {
        std::uint32_t tag = 0;
        juce::String name;
        std::uint32_t colour = 0;
        bool host = false, me = false, online = false, playing = false, recording = false;
        double position = 0.0; // the playhead (ticks)
        live::Permissions permissions; // (host: what this guest may do; guests: their own)
        bool keepFull = false;
        // round 190zz-C (I-onlineSessions:1.0:83cbad, the presence list): since when (this computer's clock, ms since
        // 1970) the person is here (online) or away, as this computer saw it
        juce::int64 since = 0;
    };

    struct ChatLine
    {
        std::uint32_t tag = 0;
        juce::String name, text;
        std::uint32_t colour = 0;
        juce::int64 at = 0; // ms since 1970 (the host's clock)
        bool mine = false;
        // round 190zz-C (presence cues, core/LiveChatLog.h): the host's number of the line (0: not numbered — an older
        // host, or not passed on yet); `pending`: typed here by a guest, not yet passed on by the host ("Sending...")
        std::uint32_t id = 0;
        bool pending = false;
    };

    // The host: opens a room on the relay (background) and waits for guests; the invite code is ready when the state is
    // live. Needs nothing saved: guests' media then go under Documents/LYNX/Session media.
    void start (const Options& options);
    // A guest: joins with the invite code (the project replaces the open one when it has arrived — the caller asked
    // about unsaved changes first).
    void join (const juce::String& code, const Options& options);
    // The guest leaves (keeps his part, or a copy if the host allowed it); the host ends the session for everybody.
    void leave();
    // The host's LYNX SHARE restarted: the session goes on from its journal (`onResumed` gets the song first); the
    // guests, waiting, reconnect by themselves.
    bool resumeHost (const juce::File& journal, const Options& options);
    // A guest's LYNX SHARE restarted (round 190ah): it goes back into the session as the same guest — same tag, area,
    // colour and permissions, no new question to the host — with the project as it had it (`onRejoined` gets that
    // song first); what it had changed and the host never confirmed is proposed again.
    bool resumeGuest (const juce::File& journal, const Options& options);

    // Session chat (round 169j): to everyone in the session.
    void sendChat (const juce::String& text);
    const std::deque<ChatLine>& getChat() const noexcept { return chat; }
    int unreadChat() const noexcept { return unread; }
    void markChatRead();
    // Round 190zz-C (audit I-liveChat:1.0:676e6d, presence cues; core/LiveChatLog.h): this person is typing (the chat's
    // text box calls it on every change; it is sent at most every 2.5 s); who is typing now (not this person); who has
    // read a line (its writer and this person aside).
    void chatTyping();
    juce::StringArray typingNames() const;
    juce::StringArray readBy (const ChatLine& line) const;
    // Round 190zz-C (audit I-liveChat:1.5:c5fa7c; 190zb decision, recommended: local-only, opt-in, per room): keep this
    // room's chat on this computer (off by default; the file stays after the session: savedChats()). Joining a room
    // whose chat is kept turns it on again and shows its earlier lines (getChatHistory()).
    void setKeepChat (bool on);
    bool keepsChat() const noexcept { return keepChat; }
    const std::deque<ChatLine>& getChatHistory() const noexcept { return chatHistory; }
    juce::String getRoomId() const { return roomId; }
    std::int64_t barTicksForChat() const; // (the presence list's "playing, bar N")
    static juce::File defaultChatFolder();
    struct SavedChat
    {
        juce::File file;
        juce::String title;
        juce::Time saved;
        int lines = 0;
    };
    static std::vector<SavedChat> savedChats (const juce::File& folder = {}); // newest first
    static std::vector<ChatLine> readSavedChat (const juce::File& file);
    // Follow the host's transport (guests): play, stop and jump with the host.
    void setFollowTransport (bool on);
    bool isFollowingTransport() const noexcept { return following; }
    // The host changes what a guest may do (and what the guest keeps at the end) during the session.
    void setPermissions (std::uint32_t tag, live::Permissions permissions, bool keepFull);
    // Round 190on (owner decision, recommended; core/LiveRekey.h): the host removes a guest from the session. The relay
    // closes their connection (the place is free at once) and keeps their address out of the room; their part stays in
    // the project. `newCode` (the default in the UI): the session gets a new invite code for new joins only — the guests
    // still connected switch to it by themselves, sealed with the old code's key. false = "Keep the same code".
    void removeGuest (std::uint32_t tag, bool newCode);
    int removedGuests() const noexcept { return removed; } // (tests: how many the host removed)
    live::Permissions myPermissions() const noexcept { return myPerms; }
    int standInsRendering() const noexcept { return rendering ? 1 : 0; }
    // the host's count of the session's audio files against its limits (round 190ah)
    const live::MediaBudget& mediaBudget() const noexcept { return budget; }
    // What the session's confirmed song is, as a hash every computer in it computes the same way (sample paths as
    // their content hashes): two computers that print the same digest at the same revision hold the same song.
    juce::String digest();
    // the session's confirmed song (the host's authority, a guest's replica); nothing outside a session (the soak's check)
    std::optional<Song> sharedSong() const;

    // --- P5-A1, remote plugins (round 190ai; core/RemotePlugins.h, engine/LiveRemotePlugins.cpp) ---------------------
    // The host shares one of its plugins with the session (opt-in per plugin, off by default, gone when the session
    // ends) or stops sharing it: guests who may edit get its name and parameter list, nothing else. false + `error`
    // when it cannot be loaded here.
    bool sharePlugin (const std::string& pluginId, bool on, juce::String* error = nullptr);
    // The host: what it shares. A guest: what the host shares with them (empty for "listen only").
    const std::vector<remoteplug::Shared>& sharedPlugins() const noexcept { return shared; }
    bool mayUseSharedPlugins() const noexcept { return ! host && state == State::live && ! myPerms.listener && ! shared.empty(); }
    // What a guest puts on a channel / an insert slot of their own to use a shared plugin.
    PluginRef sharedPluginRef (const remoteplug::Shared& plugin) const { return remoteplug::makeRef (plugin, session::hostTag); }
    // The host: who uses a plugin it plays for the session ("Rui: Channel 3").
    juce::StringArray sharedPluginUsers (const std::string& pluginId) const;
    // The name of the participant whose computer plays this plugin (empty: this one, or everyone their own).
    juce::String playedByName (const PluginRef& ref) const;
    enum class HostedState
    {
        none,       // not a plugin played by someone else's computer
        noNotes,    // nothing to render yet
        updating,   // the host is rendering it (or about to): the last render plays meanwhile
        upToDate,
        hostAway,   // the host's connection dropped: the last render plays
        notShared   // the host stopped sharing the plugin: the last render plays
    };
    HostedState hostedState (const remoteplug::Place& place) const;
    // The host: the parameter values of its running hosted plugins go into the song (what the host changed in the
    // plugin's own window reaches the guests as values, never as a state). Also done when such a window closes.
    void captureHostedValues();
    // (the UI's: whether a plugin's own editor window is open — its values are captured when it closes)
    std::function<bool (juce::AudioPluginInstance&)> hostedEditorOpen;

    // tests: the connection drops as if the network went away (the manager reconnects by itself); abandon() stops
    // everything without a word to anyone, keeping the journal (what a crash of LYNX SHARE does)
    void dropConnection (bool relayRestarting = false); // (round 190xf: true = as the relay's close 4004 "restarting")
    void abandon();

    State getState() const noexcept { return state; }
    bool isActive() const noexcept { return state != State::idle && state != State::ended; }
    bool isHost() const noexcept { return host; }
    juce::String getInviteCode() const { return inviteCode; }
    juce::String getStatus() const { return status; } // one line for the presence bar / dialogs
    std::vector<Person> getPeople() const;
    int waitingChanges() const;  // commits held while this computer records
    int pendingEdits() const;    // this computer's edits the host has not answered yet
    int mediaDownloading() const noexcept { return (int) wanted.size(); }
    std::uint32_t myTag() const noexcept { return me; }

    // the UI's hooks (message thread)
    std::function<void()> onChange;                            // state, people or status changed
    std::function<void (const juce::String&)> onHint;          // a short message for the hint bar
    std::function<void (const juce::String& name, std::function<void (bool accept)> answer)> onKnock; // host: ask
    std::function<void (const juce::String& message)> onEnded; // the session is over (why, what is kept)
    // A guest's project arrived: the caller makes it the open project (no file yet, unsaved; default: engine.setSong).
    std::function<void (Song song)> onJoined;
    // The host resumed from its journal: the caller opens this song (default: engine.setSong).
    std::function<void (Song song)> onResumed;
    std::function<void (const ChatLine& line)> onChat; // a chat line arrived (or was sent)
    // A guest came back from its journal: the caller makes this song the open project (default: engine.setSong).
    std::function<void (Song song)> onRejoined;
    // The host: a media limit was reached (round 190ah). `session` false: guest `name` has sent `used` and the next
    // file does not fit their `limit` — answer (true) raises it and fetches what was held back; unset or (false): the
    // files stay with the guest. `session` true: the whole session is at its limit (answer is empty: nothing to ask).
    struct MediaLimit
    {
        bool session = false;
        juce::String name;
        juce::int64 used = 0, limit = 0;
        std::function<void (bool raise)> answer;
    };
    std::function<void (const MediaLimit&)> onMediaLimit;

    // tests / scripted runs: a message to every guest (as the host) is counted here
    struct Stats
    {
        int sent = 0, received = 0, commits = 0, rejected = 0, mediaSent = 0, mediaReceived = 0;
        juce::int64 bytesSent = 0, bytesReceived = 0;
        int reconnects = 0, replayed = 0, resumedBySnapshot = 0, standInsRendered = 0, packedSent = 0, followed = 0;
        juce::int64 packedSaved = 0; // bytes FLAC saved on the media sent
        int hashedOffThread = 0;
        int mediaRefused = 0, rejoined = 0;
        int mediaResumed = 0; // round 190oh: transfers that went on from a piece after a drop (sender side)
        int hostedRendered = 0, valueEditsRefused = 0; // P5-A1: parts rendered for their owners, proposals over the rate limit
        // round 190xf: frames dropped before they were read (a peer not let in, or outside its channel: anything but a
        // small control message), forward-secret channels opened, guests / a host without them (before 0.1.35)
        int droppedUnadmitted = 0, channelsOpened = 0, legacyPeers = 0;
    };
    Stats getStats() const noexcept { return stats; }
    // host: the commits kept to replay to someone who comes back, and their bytes (about; round 190xf, the soak's curve)
    std::pair<std::size_t, std::size_t> replayLog() const noexcept { return authority != nullptr ? std::make_pair (authority->replayCount(), authority->replayBytes()) : std::make_pair (std::size_t {}, std::size_t {}); }
    // Does what the timer does (network events, local edits, presence, media): command-line runs without a message
    // loop call it themselves.
    void pump();
    // the confirmed revision (host: the authority's)
    std::uint64_t revision() const;

    // the serialiser's round trip (the .lynx JSON): what every peer receives (also used by the tests)
    static live::Patch roundTrip (const live::Patch& patch);
    static juce::var patchToVar (const live::Patch& patch);
    static live::Patch patchFromVar (const juce::var& v);
    // round 190wx (W6-I-1, W6-I-2): the JSON message of an opened frame ('J' text, 'Z' gzipped text): a void var when the
    // body is not canonical UTF-8, inflates past the size limit or nests past saferead::maxNesting (one frame of 20,000
    // '[' overflowed the stack of the host and of every guest). handleFrame reads through it; also used by the checks.
    static juce::var frameMessage (std::uint8_t type, const std::uint8_t* body, std::size_t size);
    // round 190xf (rest of W6-I-1): what a peer that is not let in yet may send (and what a peer with a forward-secret
    // channel may still send outside it): one small 'J' message of these kinds. Anything else is dropped before JSON.
    static constexpr std::size_t controlBytes = 4096; // (= liveadmission::controlBytes)
    static juce::var controlMessage (const std::uint8_t* plain, std::size_t size, bool toHost);
    // whether this computer talks to `relayPeer` over a forward-secret channel (tests, the session window)
    bool hasChannel (int relayPeer) const { return channels.count (relayPeer) != 0; }
    int hostRelayPeer() const noexcept { return host ? myPeer : hostPeer; }

private:
    struct Peer
    {
        int relayPeer = 0;
        std::uint32_t tag = 0;
        juce::String name, version;
        std::uint32_t colour = 0;
        bool accepted = false, asking = false;
        bool playing = false, recording = false;
        double position = 0.0;
        juce::String token;           // what it resumes with after a drop
        live::Permissions perms;
        bool keepFull = false;
        std::set<live::Key> need;     // parts it cannot play
        bool lostRev = false;         // it saw commits this host lost (a restart from an older journal)
        juce::int64 awaySinceMs = 0;  // when its connection dropped (the longest away gives its place up first)
        // round 190xf: its half of the key exchange (from its hello); a guest without one (before 0.1.35) is "legacy":
        // everything to it stays sealed with the invite code's key
        livecrypto::PublicKey exchange {};
        bool forwardSecret = false;
    };
    struct Want
    {
        int fromPeer = 0;
        std::uint32_t fromTag = 0;    // (the peer number changes when it reconnects)
        bool packed = false;          // FLAC pack pieces ('F')
        bool verifying = false;       // complete: being checked off the message thread
        bool resumeAsked = false;     // round 190oh: asked to go on from piece `got` after a drop
        juce::String name;
        juce::File file;
        int count = 0, got = 0;
        juce::int64 size = 0;
        std::vector<bool> have;
    };

    AudioEngine& engine;
    Options options;
    State state = State::idle;
    bool host = false;
    juce::String status, inviteCode;
    livecrypto::Invite invite;
    livecrypto::Keys keys;
    std::unique_ptr<livecrypto::Sealer> sealer;
    std::unique_ptr<livecrypto::Opener> opener;
    std::array<std::uint8_t, 32> openerKey {}; // (round 190oh: the session the opener belongs to)
    // round 190on: after an invite code change, the key before it still opens frames that were on the way
    std::unique_ptr<livecrypto::Opener> previousOpener;
    int removed = 0;
    void kickAtRelay (int relayPeer, bool ban, std::optional<livecrypto::Invite> next, juce::String who);
    void switchInvite (const livecrypto::Invite& next); // seal with the new key from now on, open with both
    livelink::Connection link;
    juce::String roomId, hostToken, wsUrl;
    int myPeer = 0, hostPeer = 0;
    std::uint32_t me = session::hostTag;
    std::unique_ptr<live::Authority> authority;
    std::unique_ptr<live::Replica> replica;
    std::uint64_t lastStamp = 0;
    // round 190rj: the kept-local things (live::copyKeptLocal) as last seen, and the ones already explained once
    std::optional<Song> keptSeen;
    std::set<int> keptHinted;
    void noteKeptLocal();
    std::map<int, Peer> peers; // by relay peer number
    std::uint32_t fragmentId = 0;
    std::map<int, std::map<std::uint32_t, std::vector<std::vector<std::uint8_t>>>> fragments;
    // media
    juce::File mediaFolder;
    std::map<juce::String, juce::File> served;     // sha -> a file of ours the song uses (we may send it)
    struct Hashed
    {
        juce::int64 size = 0, modified = 0;
        juce::String sha;
    };
    std::map<juce::String, Hashed> hashCache;      // path -> its hash
    std::map<juce::String, Want> wanted;           // sha -> what is arriving
    std::map<juce::String, std::vector<int>> forward; // sha -> peers waiting for it (host: a guest's file not here yet)
    struct Upload
    {
        int peer = 0;
        juce::String sha;
        juce::File file;
        int next = 0;
        bool packed = false;
    };
    std::deque<Upload> uploads;
    // 169j: work off the message thread (hashing, FLAC packs, checking what arrived) and its answers
    struct Worker;
    std::unique_ptr<Worker> io, renderer;
    std::set<juce::String> hashing;             // paths being hashed
    std::map<juce::String, juce::File> packs;   // sha -> its FLAC pack (sent instead of the file)
    std::set<juce::String> packing, unpackable; // packs being made / files FLAC does not take
    std::map<int, bool> pendingSnapshots;       // snapshots waiting for hashes (peer -> a resume)
    // reconnect
    std::map<std::uint32_t, Peer> away;         // host: guests whose connection dropped (by tag)
    livecrypto::Seed hostSeed {};               // host: its identity
    livecrypto::PublicKey hostKey {};           // guest: the host's
    juce::String resumeToken, seekNonce;        // guest
    // round 190xf: forward secrecy (core/LiveCrypto.h): a channel per connection, by relay peer (the host: one per
    // guest; a guest: the one with its host), its keys wiped when the connection ends
    struct Channel
    {
        std::unique_ptr<livecrypto::Sealer> sealer;
        std::unique_ptr<livecrypto::Opener> opener;
    };
    std::map<int, Channel> channels;
    std::unique_ptr<livecrypto::Ephemeral> myExchange; // guest: its half of the exchange it asked for (hello / resume)
    bool legacyHost = false;                           // guest: the host answered without an exchange (before 0.1.35)
    enum class Trust
    {
        control, // not let in (or outside its channel): small control messages only
        full
    };
    Trust trustOf (int from) const;
    void addExchange (juce::var& message);             // guest: a fresh half into a hello / resume
    void sendExchange (int to, const livecrypto::PublicKey& guestHalf); // host
    void onExchange (int from, const juce::var& m);    // guest
    juce::int64 droppedAtMs = 0, reconnectAtMs = 0, lastSeekMs = 0;
    int reconnectDelayMs = 1000;
    // round 190xf: the relay restarts (close 4004) or lost the room (a crash: 404 when connecting again). The host
    // registers its room again under the same id (once per drop); guests keep trying for relayGoneWaitMs.
    bool relayRestarting = false, reRegistering = false, reRegisterTried = false;
    juce::int64 relayGoneSinceMs = 0;
    void registerRoomAgain();
    bool resuming = false, abandoned = false;
    // journal (host)
    juce::File journalFile;
    bool journalDirty = false;
    juce::int64 journalDueMs = 0;
    // chat, transport, permissions
    std::deque<ChatLine> chat;
    int unread = 0;
    std::deque<juce::String> chatOutbox; // round 190xf: a guest's lines typed while its connection is down (sent when back)
    // round 190zz-C: line numbers, who read up to where, who is typing; the kept chat (core/LiveChatLog.h)
    std::uint32_t chatSeq = 0, seenSent = 0;
    std::map<std::uint32_t, std::uint32_t> chatReads;
    std::map<std::uint32_t, juce::int64> typingUntil, typingRelayed;
    juce::int64 typingSentMs = 0;
    bool keepChat = false;
    std::deque<ChatLine> chatHistory;
    void openChatLog();
    void saveChatLog();
    juce::File chatLogFile() const;
    void onSeen (std::uint32_t tag, std::uint32_t id);
    void sendReads();
    void onTyping (std::uint32_t tag);
    void resetChatCues();
    std::map<std::uint32_t, std::pair<bool, juce::int64>> presenceSince; // tag -> (here, since)
    void stampPresence();
    bool following = false;
    live::HostTransport hostTransport;
    bool haveHostTransport = false;
    juce::int64 lastFollowMs = 0, lastTransportMs = 0;
    bool sentPlaying = false;
    double sentTicks = 0.0;
    live::Permissions myPerms;
    // live stand-ins
    std::set<live::Key> myNeed, allNeed;
    std::map<juce::String, std::pair<int, juce::String>> mediaOrigin; // host: sha -> (peer, name) whose song brought it (fetched when asked)
    std::map<live::Key, std::string> renderedSig;
    juce::int64 lastNeedMs = 0, lastLocalChangeMs = 0, lastEventMs = 0, lastPingMs = 0, lastRenderCheckMs = 0;
    juce::int64 lastQueueMovedMs = 0; // round 195o: when the writer last took bytes from the link's queue (or it was empty)
    std::size_t lastQueuedBytes = 0;
    std::uint64_t needStamp = 0;
    bool rendering = false;
    std::vector<Person> people;   // as of the last "people" (guests) / recomputed (host)
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
    bool keepFull = false, editEverything = false;
    juce::int64 lastPresenceMs = 0, lastPeopleMs = 0, lastPollMs = 0;
    juce::String lastPresence, lastPeople;
    std::thread httpThread;
    struct RoomAnswer
    {
        bool done = false;
        juce::String room, hostToken, error;
        bool retry = false; // (round 190xf: registering the room again found no relay yet: try again later)
    };
    std::mutex roomLock;
    RoomAnswer roomAnswer;
    Stats stats;

    void timerCallback() override;
    void setState (State s, const juce::String& text);
    void end (const juce::String& message, bool keepPart);
    void handleEvent (const livelink::Event& e);
    void handleFrame (int from, std::vector<std::uint8_t> payload);
    void handleMessage (int from, const juce::var& m);
    void handleMediaChunk (int from, const std::uint8_t* data, std::size_t size, bool packed);
    // sends
    void sendRaw (int dest, const std::vector<std::uint8_t>& plain);
    void sendJson (int dest, const juce::var& message);
    void sendToGuests (const juce::var& message);
    // host
    void onHello (int from, const juce::var& m);
    void accept (int from);
    void sendSnapshot (int to, bool resumed = false);
    void onPropose (int from, const juce::var& m);
    void broadcastCommit (const live::Commit& c);
    void sendPeople (bool force);
    // guest
    void onSnapshot (const juce::var& m);
    void onCommit (const juce::var& m);
    void applyUpdate (const live::Replica::Update& u);
    // both
    void pollLocal();
    void sendPresence();
    juce::var commitToVar (const live::Commit& c);
    live::Commit commitFromVar (const juce::var& v, int from);
    void tokenize (Song& song);
    void detokenize (Song& song, int fromPeer);
    juce::String shaOf (const juce::File& f);
    void serve (int to, const juce::String& sha, int resumeFrom = 0, bool resumePacked = false);
    void finishMedia (const juce::String& sha, bool ok);
    juce::String nameOf (std::uint32_t tag) const;
    void releaseHeld();
    bool holding() const;
    void onRoomCreated (const juce::String& room, const juce::String& hostToken);
    void connect();
    void request (const juce::String& sha, const juce::String& name, int fromPeer);
    void pumpUploads();
    void deny (int to, const juce::String& reason);
    juce::String hostName() const;
    // 169j
    bool missingHere (const PluginRef& ref);
    bool ensureHashed (const Song& song);
    void runCompletions();
    void lostConnection (const juce::String& why);
    void scheduleReconnect();
    void sendSeek (int to);
    void onSeek (int from, const juce::var& m);
    void onHostAnswer (int from, const juce::var& m);
    void onResume (int from, const juce::var& m);
    void reroute (std::uint32_t tag, int peer);
    void sendResume();
    void onChatMessage (int from, const juce::var& m);
    void addChat (ChatLine line);
    void sendTransport();
    void followHost();
    void updateNeeds();
    void broadcastNeeds();
    void maybeRenderStandIns();
    void writeJournal (bool now);
    juce::var permsToVar (const live::Permissions& p, bool keepFull) const;
    void verifyArrived (const juce::String& sha);
    // 190ah
    struct Refused
    {
        std::uint32_t tag = 0;
        juce::String name;
        juce::int64 size = 0;
    };
    live::MediaBudget budget;                   // host
    std::map<juce::String, Refused> refused;    // host: sha -> a guest's file held back by their limit
    std::set<std::uint32_t> limitAsked;         // host: guests whose limit question is open or was answered "no"
    bool sessionLimitTold = false;
    juce::File guestJournalFile;
    std::uint64_t journalSig = 0;
    bool rejoining = false, primed = true, fetchMissing = false, quitting = false, resumeHeld = false;
    std::map<std::uint32_t, juce::int64> limitAnsweredMs; // host: when a guest's limit question was last answered "no"
    void writeGuestJournal (bool now);
    void refuse (const juce::String& sha, bool sessionWide);
    void tellSessionLimit();
    void onLimit (const juce::var& m);
    void fetchMissingMedia();
    int peerOf (std::uint32_t tag) const;
    // P5-A1 (engine/LiveRemotePlugins.cpp)
    std::vector<remoteplug::Shared> shared;     // host: what it shares; guest: what the host shares
    std::set<live::Key> hostedBusy;             // the parts being rendered for their owners (guests: as the host says)
    remoteplug::Limiter valueLimiter;           // host: parameter edits per guest
    std::map<remoteplug::Place, std::vector<std::pair<int, float>>> pushedValues; // host: the values its running instances have
    std::map<remoteplug::Place, bool> hostedOpen; // host: hosted plugins whose own window was open at the last look
    juce::int64 lastHostedMs = 0;
    mutable std::map<remoteplug::Place, std::pair<std::uint64_t, HostedState>> hostedStateCache;
    void sendShared (int to);                   // host: the list to one guest (0: to every guest)
    bool handleRemotePlugins (int from, const juce::String& type, const juce::var& m); // guest: shared / rbusy
    void hostedTick();                          // both: the session tag; host: values onto the instances, capture
    void addHostedRenders (std::vector<live::Key>& keys); // host: other people's parts it renders
    void setHostedBusy (std::set<live::Key> keys);
    bool admitHosted (std::uint32_t tag, live::Proposal& proposal); // host: clean a guest's proposal; false = over the limit
    void endHosted (bool wasHost);              // the session is over
    void captureHostedValuesAt (const remoteplug::Place& place);
};
} // namespace lynx
