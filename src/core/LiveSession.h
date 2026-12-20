#pragma once

// Online Sessions, phase 2 (docs/design/ONLINE_SESSIONS.md §1.2–§1.5 and §2, round 169b): live sessions.
//
// Host-authoritative state replication of the song's entities. No network here: the engine (engine/LiveSession.h)
// moves the messages below between computers; the tests move them inside one process.
//
// * An entity is the unit that is compared, owned and conflict-checked (§1.2.4): the globals, a channel, a pattern
//   header, the notes of one channel in one pattern (the "notes slice"), an automation, an arrangement header, a clip,
//   a mixer insert (by index), a Playlist row (by index), the participants, the links and the order of the lists.
// * A Patch carries the entities that changed, as a small Song (the "carrier": the changed entities plus id-only
//   stubs of whatever they refer to), so the engine sends it with the .lynx JSON code. Index references are matched
//   by uid on the receiving side: two computers never need the same indices.
// * Every peer (the host too) runs a Replica: confirmed state C (host revision r) + its own unconfirmed edits = the
//   working song W (the engine's). The host also runs the Authority, which orders proposals, checks permissions
//   (§2.2) and conflicts (§1.3) and commits them. Undo per user (§1.4) is selectiveRevert.

#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "core/Song.h"

namespace lynx::live
{
// 2 (round 169j): resume after a drop, chat, transport, permissions during the session, live stand-ins, FLAC media
// 3 (round 190ah): a guest whose LYNX SHARE restarted resumes as itself ("bye" with its token when it does not),
//   "perms" after a replayed resume, media limits ("limit")
// 3 (round 190ai): P5-A1 remote plugins — PluginRef::playedBy / values, the host's "shared" and "rbusy" messages
// 4: both rounds' 3 together (each was a 3 of its own on its branch: one number above both, so neither ever meets this)
constexpr int protocolVersion = 4;
// Round 190rj: the first release whose guests take the host's tempo and project settings whatever their copy's creation
// date (0.1.31.x guests keep their own; the protocol is the same, so they still join). The host is told who should update.
constexpr const char* settingsSyncSince = "0.1.32";
// (a guest of the host's own version never gets the notice: test builds before the version bump, and 0.1.32 with 0.1.32)
bool keepsOwnSettings (const std::string& guestVersion, const std::string& hostVersion);
// Round 190uy: the first release that shares the Mixer's per-insert effects switch, pinned tracks and track / insert notes.
// A copy before it still joins (the same protocol) but plays an insert whose effects are switched off with its effects on,
// shows no pins or notes, and as the host puts a newer guest's back: the newer side says who should update.
constexpr const char* insertItemsSince = "0.1.33";
// Round 190vz: 0.1.34's native effect Diptych: a 0.1.33 copy drops it from the host's insert (its slot stays empty there).
constexpr const char* diptychSince = "0.1.34";
// Every release that put something into a shared session (the live Song) that the release before cannot hold: the first
// release of each one, oldest first. It mirrors the "Save a copy for an older LYNX" steps (olderlynx::releases(), one step per
// release that changed the file; a step "0.1.33" turns the 0.1.34 file into 0.1.33's), and the app's --round190vztest and
// the unit test guestnote190vz_gate_matches_downgrade_steps fail when a step has no matching entry here, so a new
// release cannot forget it.
// Round 191k-C: 0.1.35 (the Surround Panner, the N-channel Master, the Velocity slot, Facet's band dynamics and the other
// keys of the "0.1.34" downgrade step): a 0.1.34 copy drops or ignores them.
constexpr const char* items0135Since = "0.1.35";
inline constexpr const char* itemBoundaries[] = { insertItemsSince, diptychSince, items0135Since };
// (a copy of a release before `since` met by one of `since` or later; never between equal versions)
bool missesSince (const std::string& otherVersion, const std::string& ownVersion, const std::string& since);
// the other side is behind this one on any entry of itemBoundaries (the notice's gate)
bool missesLiveItems (const std::string& otherVersion, const std::string& ownVersion);
// ... on the Mixer's effects switches, pinned tracks and notes (insertItemsSince) / on Diptych (diptychSince)
bool missesInsertItems (const std::string& otherVersion, const std::string& ownVersion);
bool missesDiptych (const std::string& otherVersion, const std::string& ownVersion);
// the "savedBy" stamp (the build that wrote it) at the head of a .lynx JSON text, "" when there is none: a guest reads the
// host's version from the snapshot's song (every release's snapshot carries it; the protocol has no host version)
std::string savedByOf (const std::string& projectJsonHead);
// how many commits the host keeps to replay to someone who reconnects (§1.5; older: a fresh snapshot)
constexpr std::size_t replayLimit = 4096;
// Round 190xf (audit W6-I, RSS growth in a two-client soak): the kept commits are bounded in bytes too (about, as
// core/SongBytes.h counts a carrier: ~20 KB for a small edit, so ~400 commits, minutes of busy editing); past it the
// oldest go, and a peer that far behind gets a fresh snapshot (as one past replayLimit always did)
constexpr std::size_t replayBytesLimit = 8u << 20;

enum class Kind : std::uint8_t
{
    globals = 1, // tempo, time signature, swing, master pitch, project switches, info, channel groups
    session,     // the participants (names, colours, reserved ranges)
    links,       // MIDI links and initial values
    order,       // the order of the channels, patterns, automations and arrangements
    arrangement, // an arrangement's name, loop and markers (a = uid)
    channel,     // a = uid
    pattern,     // a pattern's header: everything but its notes (a = uid)
    notes,       // the notes of channel b in pattern a
    automation,  // a = uid
    clip,        // a = uid (the arrangement it is in is part of it)
    insert,      // a = mixer index (0 = Master)
    row          // a = Playlist row
};

struct Key
{
    Kind kind = Kind::globals;
    std::uint64_t a = 0, b = 0;
    auto operator<=> (const Key&) const = default;
};
std::string toString (const Key& k);              // "c:0000010000000003" … (the wire form)
std::optional<Key> keyFromString (const std::string& s);
// for the hint bar: "Pattern 3", "Insert 12", "Kick"; `translate` maps each TR_NOOP template (ui tr()) - empty: English
using Translate = std::function<std::string (const char* english)>;
std::string describe (const Key& k, const Song& song, const Translate& translate = {});

// What changed between two states: `changed` keys take their value from `carrier`, `removed` keys are deleted.
struct Patch
{
    std::vector<Key> changed, removed;
    Song carrier;
    bool empty() const noexcept { return changed.empty() && removed.empty(); }
    std::vector<Key> keys() const;
};

// The patch that turns `from` into `to` (only = restrict to these keys).
Patch diff (const Song& from, const Song& to, const std::set<Key>* only = nullptr);
// Applies the patch (the keys `filter` accepts) to `target`, keeping its local view (current pattern / arrangement,
// mode, loop, row heights, who "me" is, the uid counter). Deleted channels / patterns / automations go through
// Song::removeChannel & co., so their ripples are the same as a local edit's.
void apply (Song& target, const Patch& patch, const std::function<bool (const Key&)>& filter = {});
// Whether the entity is the same in both songs (absent in both = same).
bool same (const Song& a, const Song& b, const Key& key);
// Every key present in the song.
std::set<Key> keysOf (const Song& song);

// The song's local view, copied from `from` onto `to` (what apply keeps): what each person has on screen.
void copyLocalView (const Song& from, Song& to);
// Round 190rj: the song-level things an Online Session does not share yet (VCAs, main volume, modulators, the clip
// grid, the groove pool, mix snapshots, Master look). Each copy keeps its own: the rebase on a commit rebuilt the song
// from the shared state and put them back to their session-start values, so a change of them was lost at the next edit
// anyone made. A guest gets the host's at join. Sharing them is 0.1.33 work (tracker/QUEUE-0.1.33.md item 11).
enum class KeptLocal : std::uint8_t { vcas, mainVolume, modulators, clipGrid, grooves, mixSnapshots, masterLook };
constexpr int keptLocalCount = 7;
void copyKeptLocal (const Song& from, Song& to);
// the kept-local things that differ between a and b
std::vector<KeptLocal> keptLocalChanges (const Song& a, const Song& b);
// the item's name as the UI shows it (an English key of the translation tables)
const char* keptLocalName (KeptLocal item);

// --- ownership (§2.2) -------------------------------------------------------------------------------------------------

struct Permissions
{
    bool editEverything = false; // the host's "Edit everything" for this participant
    bool listener = false;       // no edits at all
    bool settings = false;       // "Tempo & project settings": the globals and the arrangements' markers (§2.3)
    bool operator== (const Permissions&) const = default;
};
// Whether participant `tag` may change (or create / delete) `key`, judged on the state `song`, with `proposed` the
// song the change comes from (a new entity is judged by its uid there). The host may change everything.
bool mayEdit (std::uint32_t tag, const Permissions& perms, const Key& key, const Song& song, const Song& proposed);
// The participant who owns the entity (for the area colours and the hint "Owned by …"; 0 = nobody / unknown).
std::uint32_t ownerOf (const Key& key, const Song& song);

// --- messages ---------------------------------------------------------------------------------------------------------

struct Proposal
{
    std::uint32_t seq = 0;      // the proposer's own counter
    std::uint64_t baseRev = 0;  // the revision the proposer had confirmed when he made it
    Patch patch;
};

struct Commit
{
    std::uint64_t rev = 0;       // the host revision this commit makes
    std::uint32_t origin = 0;    // whose proposal it is (participant tag)
    std::uint32_t seq = 0;       // the proposal's seq (0: none)
    Patch patch;                 // what changed (may be empty: everything was rejected)
    std::vector<Key> rejected;   // the proposal's keys that were not accepted (only meaningful for the origin)
    std::string reason;          // why, for the hint bar ("owned" / "conflict")
};

// The serialiser's round trip (the engine: the .lynx JSON; tests: identity or a rounding fake). A patch is applied
// everywhere only in the form every peer receives, so all copies stay bit-identical.
using Codec = std::function<Patch (const Patch&)>;

// --- the host's authority -------------------------------------------------------------------------------------------

class Authority
{
public:
    // `startRev`: the revision `initial` is at (a host that restarted from its journal goes on counting from there).
    // `epoch`: this run of the host — a host that restarts from a journal older than what its guests saw makes new
    // revisions with the old numbers, so revisions are only comparable within one epoch.
    Authority (Song initial, Codec codec, std::uint64_t startRev = 0, std::uint64_t epoch = 0);
    std::uint64_t epoch() const noexcept { return epochId; }

    const Song& confirmed() const noexcept { return state; }
    std::uint64_t revision() const noexcept { return rev; }

    void setPermissions (std::uint32_t tag, Permissions p) { perms[tag] = p; }
    Permissions permissionsOf (std::uint32_t tag) const;

    // The commits after revision `rev` (to replay to someone who reconnects), oldest first; nullopt when they are no
    // longer all kept (replayLimit) or `rev` is not one of ours: that peer needs a fresh snapshot.
    std::optional<std::vector<Commit>> since (std::uint64_t rev) const;
    // The same for a peer that comes back from epoch `fromEpoch` (another epoch: always a snapshot).
    std::optional<std::vector<Commit>> since (std::uint64_t rev, std::uint64_t fromEpoch) const;
    // Whether a peer at (fromEpoch, rev) saw commits this host no longer has (it restarted from an older journal).
    bool lostCommitsOf (std::uint64_t fromEpoch, std::uint64_t rev) const noexcept { return fromEpoch != epochId && rev > startRevision; }

    // Who changed each entity last (the conflict check, §1.3): kept in the host's journal so a restarted host judges
    // the edits that were waiting the same way.
    struct Change
    {
        std::uint64_t rev = 0;
        std::uint32_t origin = 0;
    };
    const std::map<Key, Change>& changes() const noexcept { return lastChange; }
    void restoreChanges (std::map<Key, Change> c) { lastChange = std::move (c); }

    // Orders one proposal: checks permissions and conflicts per entity, applies what passes, runs the normalisations
    // every edit runs (pattern lengths move their clips) and returns the commit to broadcast (rev + 1 when anything
    // changed). Ripples (an entity changed as a consequence of an allowed edit, the same way here) are accepted.
    Commit propose (std::uint32_t origin, const Proposal& proposal);

    // The host changes the participants (join, leave, colours): a commit like any other.
    Commit setParticipants (const std::vector<SessionParticipant>& participants);

    std::size_t replayBytes() const noexcept { return logBytes; } // what the kept commits hold (about; round 190xf)
    std::size_t replayCount() const noexcept { return log.size(); }

private:
    Song state;
    std::uint64_t rev = 0, startRevision = 0, epochId = 0;
    Codec codec;
    std::map<std::uint32_t, Permissions> perms;
    std::map<Key, Change> lastChange;
    std::deque<Commit> log; // the last replayLimit commits that changed something
    std::deque<std::size_t> logSizes; // (round 190xf) each kept commit's bytes, about
    std::size_t logBytes = 0;
    Commit commitPatch (std::uint32_t origin, std::uint32_t seq, Patch patch);
};

// --- every peer's replica -------------------------------------------------------------------------------------------

class Replica
{
public:
    // `snapshot` at host revision `rev`; `me` = this participant's tag.
    Replica (Song snapshot, std::uint64_t rev, std::uint32_t me, Codec codec);

    std::uint32_t me() const noexcept { return tag; }
    std::uint64_t revision() const noexcept { return rev; }
    const Song& confirmed() const noexcept { return state; }
    int pending() const noexcept { return (int) inflight.size(); }
    // commits received but not yet put into the working song (while this peer records, §1.3)
    int waiting() const noexcept { return (int) (rev - appliedRev); }

    // The local edits not sent yet, as a proposal (none when nothing changed since the last one).
    std::optional<Proposal> poll (const Song& working);

    struct Update
    {
        std::optional<Song> working;   // the new working song, when it changed
        std::vector<Key> rejected;     // own edits the host did not accept (they were undone here)
        std::string reason;
        bool gap = false;              // a revision is missing: ask for a fresh snapshot
    };
    // A commit from the host. With `hold` (recording / playing a take), the working song is left as it is until
    // release() (the confirmed state still moves on).
    Update onCommit (const Commit& commit, const Song& working, bool hold = false);
    // Puts the commits held back so far into the working song.
    Update release (const Song& working);

    // Reconnect (§1.5), after the host replayed what this peer missed: the edits sent but never confirmed (lost with
    // the connection) are proposed again at the next poll, with the oldest base they had, so the host's conflict check
    // judges them as it would have the first time.
    void resend();
    // Reconnect with a fresh snapshot instead (the host no longer had the commits, or restarted): the confirmed state
    // becomes `snapshot` at `rev`; this peer's unconfirmed edits go on top of it (and, when the host is behind this
    // peer — it lost commits in a crash —, the changes of this peer's own area it no longer has). Returns the new
    // working song; the next poll proposes what it has on top of the snapshot.
    Song resume (Song snapshot, std::uint64_t rev, const Song& working);
    // (`hostLost`: the host restarted behind this peer — Authority::lostCommitsOf)
    Song resume (Song snapshot, std::uint64_t rev, const Song& working, bool hostLost);
    // the host epoch the confirmed state belongs to (Authority::epoch)
    std::uint64_t epoch = 0;

    // A guest's own LYNX SHARE restarted (round 190ah): its journal holds base() at baseRevision() — the confirmed
    // state the working song was last rebased on — and the working song. A replica made again from those, then
    // restored(), resumes like one whose connection dropped: the host replays what it missed (or sends a snapshot),
    // and what the working song has on top of the base is proposed again with that old base (the conflict check
    // judges it as it would have the first time). `firstSeq`: above every seq the earlier run used, so an answer to
    // one of its proposals is never taken for an answer to a new one.
    const Song& base() const noexcept { return applied; }
    std::uint64_t baseRevision() const noexcept { return appliedRev; }
    std::uint32_t sequence() const noexcept { return seq; }
    void restored (std::uint32_t firstSeq);

private:
    Song state;          // C
    Song applied;        // the C the working song was last rebased on
    Song lastSent;       // the working song as of the last proposal (rebased like W)
    std::uint64_t rev = 0, appliedRev = 0;
    std::uint32_t tag = 0, seq = 0;
    Codec codec;
    std::map<std::uint32_t, Patch> inflight; // sent, not committed yet (unrounded values, to recognise them)
    std::map<std::uint32_t, std::uint64_t> inflightBase; // their base revisions
    std::optional<std::uint64_t> resendBase;  // the next proposal's base after a reconnect
    std::vector<std::pair<std::uint32_t, Commit>> acks; // own commits applied to C but not yet to W (hold)
    Update rebase (const Song& working);
};

// --- undo per user (§1.4) -------------------------------------------------------------------------------------------

// Undo one local step: each entity the step changed (between `before` and `after`) goes back to its `before` state
// when it still is as the step left it; entities someone else changed since are kept and listed in `skipped`. Redo
// is the same call with before and after swapped.
Song selectiveRevert (const Song& current, const Song& before, const Song& after, std::vector<Key>* skipped = nullptr);

// --- media limits (round 190ah, ONLINE_SESSIONS.md §8.4) ------------------------------------------------------------

// What one guest may send into a session before the host is asked (the host can raise it, per guest), and what one
// session may move through the relay in all (fixed: the relay's own limit per room is above it). Bytes as they
// travel (a FLAC pack counts as its packed size).
constexpr std::int64_t guestMediaBytes = (std::int64_t) 1 << 30;
constexpr std::int64_t sessionMediaBytes = (std::int64_t) 8 << 30;

// The host's count of the session's media (kept in its journal).
struct MediaBudget
{
    enum class Verdict
    {
        ok,
        guestLimit,  // that guest has sent its share: the host is asked whether to raise it
        sessionLimit // the session as a whole is at its limit
    };
    std::int64_t guestLimit = guestMediaBytes, sessionLimit = sessionMediaBytes;
    std::int64_t session = 0;                      // media bytes the host sent and received so far
    std::map<std::uint32_t, std::int64_t> used;    // by guest: what the host received from them
    std::map<std::uint32_t, std::int64_t> raised;  // by guest: their own limit, once the host raised it

    std::int64_t limitOf (std::uint32_t tag) const;
    std::int64_t usedBy (std::uint32_t tag) const;
    // A file of `bytes` that guest `tag` starts sending to the host.
    Verdict admit (std::uint32_t tag, std::int64_t bytes) const;
    // A file of `bytes` the host is about to send (or pass on) to a guest.
    Verdict admitOut (std::int64_t bytes) const;
    void received (std::uint32_t tag, std::int64_t bytes);
    void sent (std::int64_t bytes);
    // The host said yes: that guest's limit doubles until `bytes` more fit (never above the session's).
    void raise (std::uint32_t tag, std::int64_t bytes);
};
// "1.5 GB", "320 MB" (for the messages; binary units, the way file managers on Windows show them)
std::string mediaSize (std::int64_t bytes);

// --- session chat (round 169j) ----------------------------------------------------------------------------------------

constexpr std::size_t chatMaxBytes = 600; // one message (UTF-8)
constexpr std::size_t chatKeep = 300;     // lines each computer keeps
// The text as it is sent / shown: control characters out (a line break stays), spaces trimmed, at most chatMaxBytes
// (never cutting a UTF-8 sequence); empty = nothing to send.
std::string cleanChat (const std::string& text);

// --- follow the host's transport (round 169j) ------------------------------------------------------------------------

struct HostTransport
{
    bool playing = false;
    bool songMode = true;
    double ticks = 0.0;   // the host's playhead when it sent this
    double bpm = 120.0;
    double atMs = 0.0;    // this computer's clock when it arrived
};
struct FollowAction
{
    enum class Type
    {
        none,
        play, // seek to `ticks` and play
        stop,
        seek  // playing already: jump to `ticks`
    };
    Type type = Type::none;
    double ticks = 0.0;
    bool songMode = true;
};
// Where the host's playhead is now (it moves on at its tempo while playing).
double hostTicksAt (const HostTransport& host, double nowMs) noexcept;
// What this computer does to follow: start / stop with the host, and jump when it is more than `toleranceTicks` (one
// beat by default) away from where the host's playhead is now.
FollowAction follow (const HostTransport& host, double nowMs, bool playing, bool songMode, double ticks, double toleranceTicks = ppq);

// --- live stand-ins (round 169j, ONLINE_SESSIONS.md §4.2) -------------------------------------------------------------

// The channels (Kind::channel, a = uid) and inserts (Kind::insert, a = index) of `song` that this computer cannot play
// (`missing` says a plugin is not installed here): someone else's stand-ins must play them.
std::set<Key> unplayable (const Song& song, const std::function<bool (const PluginRef&)>& missing);
// Of the parts someone needs (`needed`), the ones participant `me` renders: his own, all of whose plugins are here.
std::vector<Key> toRender (const Song& song, const std::set<Key>& needed, std::uint32_t me, const std::function<bool (const PluginRef&)>& missing);
} // namespace lynx::live
