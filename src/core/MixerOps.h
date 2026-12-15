#pragma once

// Mixer workflow operations (docs/WORKFLOW_FL.md P2: insert multi-selection and reordering, routing and
// sidechain gestures, linking channels, effect slot reordering). Pure functions over the Song model:
// no JUCE, unit-tested in tests/WorkflowP2Tests.inc.

#include <atomic>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "core/Song.h"

namespace lynx::mixerops
{
// Round 190zk (audit E-smartDisable a24bfd; LYNX extra "mixer.sleepingSlots", on by default, visual only): the Effects
// panel dims the LED of a slot the renderer leaves out while it sleeps (smart disable, sleep while stopped, play sleep:
// ProcessTimes::slotAsleep) and its hint says why. FL Studio shows nothing.
inline std::atomic<bool>& showSleepingSlots() noexcept
{
    static std::atomic<bool> on { true };
    return on;
}

// Every reference to an insert in `song` (channels, Playlist tracks, sends, side-chains, slot sends, automation, links,
// mix snapshots) through `map` (old insert -> new number; -1 = gone: sends removed, channels to the Master, automation
// without a target). The mixer itself is not reordered (round 190pe, core/TrackImport.h).
void remapInsertReferences (Song& song, const std::function<int (int)>& map);

// Swaps inserts a and b (both >= 1): everything that refers to them by number follows (channel routing,
// sends, sidechain inputs, automation and MIDI targets, controller sources).
void swapTracks (Song& song, int a, int b);

// FL's Current (C) track (round 190mv, DF-82; MixerTrack::current): its index (the last mixer track) or -1; whether `t`
// is it; adds it when the song has none (returns its index, -1 when the mixer is full); and moves it back to the end
// after an edit added inserts past it (every reference follows, as insertTracks). An insert added past the end of a
// mixer with a Current track takes the Current track's place (its number) and the Current track moves one on.
int currentTrack (const Song& song) noexcept;
bool isCurrentTrack (const Song& song, int t) noexcept;
// The mixer's last insert, the Current track left out (0 = only the Master). FL's target mixer track box ends there
// (round 190tv: Alt+wheel's top stop).
int lastInsert (const Song& song) noexcept;
int addCurrentTrack (Song& song);
bool keepCurrentLast (Song& song);

// Moves the selected inserts left (delta < 0) or right by one place as a block; the Master never moves.
// `selection` is updated. Returns false when nothing moved.
bool moveTracks (Song& song, std::vector<int>& selection, int delta);

// Inserts a blank insert at `at` (1..size; FL's "Insert one"): the inserts from `at` on move one place right,
// everything that refers to them follows, and default names ("Insert n") follow their new number.
// False when the mixer is full or `at` is out of range.
bool insertTrack (Song& song, int at);

// Deletes insert `t` (FL's "Delete"): the following inserts move one place left and a blank insert takes the
// last place, so the count stays. Channels on it go to the Master, sends to it and sidechains from it are
// removed. False for the Master or out of range.
bool deleteTrack (Song& song, int t);

// FL's "Delete" on the selected mixer tracks (round 186c; REA FUN_012a5b60 / FUN_012a5280, checked in FL 2026):
// every insert of `tracks` (the Master is skipped) goes. A track that sent into a deleted insert now sends to that
// insert's own destinations (FL 21's fix 19603), so the signal still reaches where it went. Playlist audio /
// instrument tracks linked to a deleted insert follow `linked`: `unlink` keeps the Playlist track (and its name) as
// an unassigned track, `deleteToo` resets it (FL's "Delete tracks and channels": default name, unassigned) and
// deletes the channel of an instrument track. Returns how many inserts were deleted.
enum class LinkedPlaylistTracks
{
    unlink,
    deleteToo
};
// `keepLostLinks` (LYNX's option, pain point 1; off = FL): every send into a deleted insert also stays as a
// MixerTrack::lostSends entry, drawn greyed, until reconnectLostSend or removeLostSends.
int deleteTracks (Song& song, std::vector<int> tracks, LinkedPlaylistTracks linked = LinkedPlaylistTracks::unlink, bool keepLostLinks = false);
// Turns lost send `index` of `track` into a send to insert `to` at its level. False when that route isn't possible
// (out of range, itself, or a cycle).
bool reconnectLostSend (Song& song, int track, int index, int to);
// Removes lost send `index` of `track` (all of them for −1).
void removeLostSends (Song& song, int track, int index = -1);

// The Playlist audio / instrument tracks linked to one of `tracks` (FL asks "Delete tracks and channels" or
// "Unlink tracks and channels" when there is one; FUN_012a5b00): an audio track by its mixer track, an instrument
// track by its channel's mixer track.
std::vector<int> playlistTracksLinkedTo (const Song& song, const std::vector<int>& tracks);

// Routes `channels` to insert `track` (all of them), or, with `startingHere`, to consecutive inserts from
// `track` on (adding inserts as needed, up to maxMixerTracks), each insert taking its channel's name and colour (FL's
// Ctrl+Shift+L, issue #357). Returns the insert of each channel.
std::vector<int> linkChannels (Song& song, const std::vector<int>& channels, int track, bool startingHere);

// Removes the unused inserts (Song::insertInUse) at the end of the mixer, keeping at least `keep` inserts (round 163,
// Mixer › "Remove unused inserts at the end"). Returns how many were removed.
int removeUnusedTrailingInserts (Song& song, int keep = 0);

// --- FL's Mixer menu › Options › "Trim unused tracks" (round 190jv; REA FUN_012a6920 / FUN_012a65c0 / FUN_0127bcc0 /
// FUN_012a5280 in FLEngine_x64.dll, docs/analise/REA_rodada190jv.md) ---------------------------------------------------
// FL asks "Select the mixer track types to be removed." with two exclusive choices:
enum class TrimUnused
{
    unlinkedOnly,       // "Unlinked tracks only" (the default): unlinked, no effect and no name of its own
    unlinkedAndNonEmpty // "Unlinked and non-empty tracks": every unlinked track, also with effects or a name
};
// FL's "linked" test of insert `t` (FUN_0127bcc0): a channel plays into it, a Playlist audio track is linked to it, or a
// route goes from another insert into it or from it to another insert (a level-0 sidechain route too; the route to the
// Master does not count). FL ignores a fader, pan, mute, colour, audio input or automation (a track in that state is
// trimmed). LYNX adds the plugins' own references to an insert (a side-chain source, Fruity Send / Patcher / Transmitter /
// EQUO / Transporter sends, a hosted plugin's routed outputs, Soundfont reverb / chorus, Voltage Controller outputs):
// FL refuses the whole trim while any plugin has such "side routing" (it cannot renumber them), LYNX renumbers them, so
// such an insert just counts as linked. The Master is always linked.
bool insertLinked (const Song& song, int t);
// FL's "non-empty" insert (FUN_0127c030 / record +0x0C): an effect in a slot, or a name of its own.
bool insertNonEmpty (const Song& song, int t);
// The inserts "Trim unused tracks" removes in `mode`, ascending (never the Master).
std::vector<int> unusedTracks (const Song& song, TrimUnused mode);
// Removes `tracks` (FL's trim, FUN_012a5280 with flags 0x11: no rerouting of feeders, one undo step "trim unused mixer
// tracks"): the inserts above move down, every reference follows (channels, Playlist tracks, sends, side-chains, slot
// sends, automation, links, VCAs, snapshots), default names follow their new number, and the mixer gets shorter by
// that many — it does not keep its count as Delete does. Returns how many were removed.
int trimTracks (Song& song, std::vector<int> tracks);
// unusedTracks + trimTracks in one call (what the menu item does after "Yes").
int trimUnusedTracks (Song& song, TrimUnused mode);

// Mixer menu › "Show only used inserts" (round 163; the rule made exact in round 190am): which strips take no room.
// An insert is hidden only when ALL of these hold:
//  - it is not the Master;
//  - it is not in `keep` (the selected inserts, those brought back with "+", and those whose meter moved: an insert
//    that receives audio always shows);
//  - nothing uses it (Song::insertInUse): no channel plays into it, no insert sends to it and it sends nowhere but
//    the Master, no effect slot, no audio input, no Playlist track link, no effect's sidechain or extra output points
//    at it, its name, fader, pan, separation, mute, solo, colour, EQ and output are the defaults, nothing automates it.
// Returns one flag per insert plus one for the "+" button (never hidden). Nothing in the song changes.
std::vector<bool> hiddenUnusedInserts (const Song& song, const std::set<int>& keep);

// Issue #221 (round 190ng): "Show only used inserts" after a delete. FL keeps the count (the inserts after a deleted one
// move one place left and a blank one comes at the end), so deleting an empty insert that "+" had brought back left a
// blank insert under the same number, shown (it was still in the kept set and selected): Del looked like it did nothing.
// `revealedAfterDelete`: the kept set with the deleted numbers gone and the later ones moved left as their inserts did.
std::set<int> revealedAfterDelete (const std::set<int>& revealed, std::vector<int> deleted);
// The insert to select after deleting from `firstDeleted` on: FL keeps the number (`usedOnly` off); with only the used
// inserts shown, that number when its insert shows (in use or kept), else the nearest shown one before it (the Master
// at worst), so no blank insert comes back into view.
int selectionAfterDelete (const Song& song, const std::set<int>& revealed, int firstDeleted, bool usedOnly);

// #226 (round 190nq): the name an automation clip gets when the mixer track it controlled is deleted (once: deleting
// another track later doesn't add it again).
inline std::string targetDeletedName (const std::string& name)
{
    static const std::string mark = " (target deleted)";
    return name.size() >= mark.size() && name.compare (name.size() - mark.size(), mark.size(), mark) == 0 ? name : name + mark;
}

// #225 (round 190nq): FL 2026's Left / Right (and Ctrl / Shift + Left / Right) in the focused Mixer select the previous /
// next mixer track, one track, nothing moved ([SHOT] 190nq mixkeys: HI TOM -> Right -> CRASH 2). The track `delta` steps
// from `from` among `count` tracks (0 = Master), skipping the ones `hidden` says are not shown; it stays put at the ends.
template <typename Hidden>
int neighbourTrack (int count, int from, int delta, Hidden&& hidden)
{
    if (count <= 0)
        return 0;
    auto at = from < 0 ? 0 : (from >= count ? count - 1 : from);
    const auto step = delta < 0 ? -1 : 1;
    for (auto left = delta < 0 ? -delta : delta; left > 0; --left)
    {
        auto next = at + step;
        while (next >= 0 && next < count && hidden (next))
            next += step;
        if (next < 0 || next >= count)
            break;
        at = next;
    }
    return at;
}

// Channels whose output goes to `track`.
std::vector<int> channelsOn (const Song& song, int track);

// Makes sure insert `track` exists, adding default inserts ("Insert n") up to it — like FL, a channel can be routed to
// any insert, not only to those the mixer shows yet (round 162, issue #9). Returns `track` clamped to 0..maxMixerTracks-1.
int ensureInsert (Song& song, int track);
// Routes channel `channel` to insert `track` (0 = Master), adding the inserts up to it when needed.
void routeChannel (Song& song, int channel, int track);

// Sends each source insert to `to` (0 = Master). `only`: the source stops sending anywhere else. Sources
// that would make a cycle are skipped. Returns how many were routed.
int routeTo (Song& song, const std::vector<int>& sources, int to, bool only);

// Sidechain link: a level-0 send from `from` to `to` (so `from` is processed first) and every compressor
// or vocoder on `to` without a side input listens to `from`. Returns how many effects now listen.
int sidechainTo (Song& song, int from, int to);

// FL's inputs list of an insert (REA_rodada22 §1, round 188d [EXEC]): [the insert itself, then every insert routed
// to it — at any level, level 0 = sidechain only — in ascending order]. A plugin's "sidechain index" k in the
// wrapper's Processing › Connections picks entry k (0 = the insert's own audio).
std::vector<int> insertInputs (const Song& song, int track);
// The source insert of sidechain index k on `track`, or −1 (k ≤ 0, or past the list)
int sidechainIndexSource (const Song& song, int track, int k);
// The index of `source` in `track`'s inputs list, or 0 when it is not there
int sidechainIndexOf (const Song& song, int track, int source);

// The effects a sidechain link feeds (round 170h): LYNX's Compressor, FL's Fruity Limiter / Fruity Compressor
// (FL users sidechain with these) and the vocoder.
bool listensToSidechain (EffectKind kind) noexcept;
// Round 177d (the user's decision on an FL wishlist item): LYNX's own dynamics whose live meter 0 is their gain
// reduction, 0..1 over 0..30 dB (Effect::controlOutput; published for every slot in ProcessTimes::effectMeters): the
// Compressor, Apex Limiter, Crest Compressor, Sentry Gate, Quell Denoiser, Ridge Strip, Glow Leveler and Hush De-esser.
// The mixer strip shows a gain-reduction meter only when it holds one of them.
bool reportsGainReduction (EffectKind kind) noexcept;
constexpr float gainReductionRangeDb = 30.0f;
// The one insert whose send into `to` is a sidechain link (a level-0 send, as "Sidechain to this track" makes
// it), or -1 when there is none or more than one.
int soleSidechainSender (const Song& song, int to);
// Round 170h: a dynamics effect just added to `to` (slot `slot`, no side input yet) listens to the
// sole sidechain sender — "Sidechain to this track", then add the compressor, works in that order too.
// Returns whether it was linked.
bool linkAddedSidechain (Song& song, int to, int slot);

// --- One-click sidechain (round 177b) -------------------------------------------------------------------
// The effects that read a side input (Effect::setSidechain): the compressors, limiters, gates, de-esser, vocoders,
// Facet EQ, LuxeVerb, Transmitter, Transporter and Patcher. A hosted plugin listens when it has a second input bus
// (asked of the instance, outside core: pluginhost::sideInputChannels).
bool acceptsSidechain (EffectKind kind) noexcept;
enum class SidechainPick
{
    linked,     // slot `slot` of `to` now listens to `from` (a level-0 send was added when there was no route)
    cleared,    // from < 0: the slot listens to nothing (the routing is left as it is, as FL leaves its sends)
    cycle,      // `from` is fed by `to`: a sidechain would make a loop, nothing changed
    invalid     // no such insert / slot
};
// The wrapper's "Sidechain from" picker: slot `slot` of insert `to` listens to insert `from` (`second`: the second side
// input, a vocoder's carrier). Like FL's "Sidechain to this track", a missing route becomes a level-0 send, so `from`
// is processed first and still goes to the Master and its other sends; an existing route keeps its level. On the
// Master (`to` = 0) no route is needed (every insert plays before it).
SidechainPick sidechainFrom (Song& song, int to, int slot, int from, bool second = false);

// Moves effect slot `from` to position `to` of the same insert (the others shift); automations follow. The rows the
// effects showed in stay in use (the moved effect takes the row of the one it lands on).
bool moveEffectSlot (Song& song, int track, int from, int to);

// --- FL's slot places (round 170b, REA FUN_01233b30 / FUN_012ab750) --------------------------------------------------
// The mixer row of each effect of a chain (EffectSlot::row; -1 = right after the previous one); rows always grow along
// the chain and stay below maxEffectSlots (the last ones are pulled up when needed).
std::vector<int> effectRows (const std::vector<EffectSlot>& effects);
// The index of the effect in `row`, or -1 (an empty slot).
int effectAtRow (const std::vector<EffectSlot>& effects, int row);
// The effect slot rows an insert shows (PR #260 / round 190qf, FL 2026.2): MixerTrack::slotRows (0 = FL's 10), or more
// when an effect sits further down; 1 .. maxEffectSlots.
int effectRowCount (const MixerTrack& track);
// FL 2026.2's "+" tab under the slots: one more row (false at maxEffectSlots). removeEffectRow is LYNX's own (FL 2026.2's
// notes and video show no way to take a slot away; to verify with 2026.2): one row less, only when the last row is empty
// (false at 1 row).
bool addEffectRow (Song& song, int track);
bool removeEffectRow (Song& song, int track);
// FL 2026.2's General setting "Number of effect slots on new mixer tracks" (10 as in FL; 1 .. maxEffectSlots), given to
// the inserts the user adds (insertTracks, trackmodes::addMixerTrack, the mixer's "+"); imports and new projects keep 10.
int& newTrackSlots() noexcept;
void giveNewTrackSlots (MixerTrack& track) noexcept;
// FL's move: effect `index` goes to `row`; an effect already there takes its old row (the two swap), an empty row
// just takes it. The chain order follows the rows; automations follow the effects. False when nothing changed.
bool moveEffectToRow (Song& song, int track, int index, int row);
// FL's Move up / Move down and the wheel over a slot: one row up (-1) or down (+1), wrapping around the rows shown as FL
// does around its 10 (slot 1 up = the last slot; effectRowCount). Returns the effect's new index, or -1.
int moveEffectBy (Song& song, int track, int index, int delta);
// Adds `fx` into the empty `row` (FL: a plugin picked on an empty slot lands in that slot). Returns its index, or -1
// (row taken, insert full).
int insertEffectAtRow (Song& song, int track, EffectSlot fx, int row);
// The audio clip menu's "Pitch-correct sample" / "Time-warp sample" and the Sampler waveform menu's "Edit in pitch
// corrector" / "Edit in time warper" (round 190gw; live check 190gu B3: FL opens Newtone / Newtime on the Master, its
// window "Newtone (Master)", with the clip's sample loaded): LYNX's Newtone / Newtime (`kind`) on the Master, the first
// one there or a new one in the first empty slot, with `path` loaded (its earlier edits go, as with any new sample).
// Returns the slot's index on the Master, -1 when the Master has no empty slot left or `kind` is neither.
int openSampleInMasterEditor (Song& song, EffectKind kind, const std::string& path);
// Removes effect `index`; the others keep their rows (FL leaves the slot empty).
void removeEffectKeepRows (Song& song, int track, int index);
// Removes every effect of `kind` from every mixer track, each slot left empty (FL's Tools › Macros › "Remove all Edison
// instances", round 190cd). Returns how many were removed.
int removeEffectsOfKind (Song& song, EffectKind kind);

// --- FL's mixer track menu (REA round 143) ---------------------------------------------------------------
// "Reset selected track(s) to default": level, pan, stereo separation, phase, swap and EQ back to the defaults,
// mute and solo off, every effect removed as FL's Default.fst does, the name and colour back to the defaults (FL 2026,
// live check 190rc); the routing stays.
void resetToDefault (Song& song, const std::vector<int>& tracks);
// FL's "Solo selected track(s)" (S) and "Alt solo selected track(s)" (Alt+S) (FUN_0127c2a0 → FUN_0127bb10,
// REA_rodada167l §4): the targets play with their path to Master; the alt solo also keeps the tracks that feed them.
// Again on the same solo clears it; one kind on the other kind switches to it.
void soloSelected (Song& song, const std::vector<int>& targets, bool alt);
// FL's mute-switch modifiers (manual "Mixer › Mute Switch", round 190kn): Ctrl+right-click = "Unmute All" (every insert
// unmuted and every solo cleared; a track with its state locked keeps its mute), Shift+click = "Lock/Unlock State".
void unmuteAll (Song& song);

// Round 190qh (D2-MX1, a LYNX extra after Studio One's Ctrl+Shift+S / M): "Un-solo all / restore" and "Un-mute all /
// restore". With a solo (a mute) on, the call clears every one and remembers them in `memory`; with none on, it brings
// the remembered ones back (an insert counts only while it keeps its place and name). Mutes: the inserts and the
// Master; a track whose state is locked (FL's Shift+click) keeps its mute, as FL's Unmute All. Returns what it did.
struct SwitchMemory
{
    struct Entry
    {
        int track = 0;
        std::string name;
        bool soloSources = true; // (solos: FL's alt solo)
    };
    std::vector<Entry> entries;
};
enum class SwitchRestore { nothing, cleared, restored };
bool anySolo (const Song& song) noexcept;
bool anyMute (const Song& song) noexcept; // (a locked mute doesn't count: the action leaves it)
SwitchRestore unsoloAllOrRestore (Song& song, SwitchMemory& memory);
SwitchRestore unmuteAllOrRestore (Song& song, SwitchMemory& memory);
// The remembered entries that would come back now (the chip shows "restore" while there are some)
bool canRestore (const Song& song, const SwitchMemory& memory) noexcept;

// Round 190qh (D2-MX8, a LYNX extra): "Input monitoring on/off" for one track. Off → On; On → the mode it had before
// (`before`, kept by the caller; When armed for an insert without one, Off for the Master). Returns the new mode.
InputMonitor toggledMonitor (const Song& song, int track, InputMonitor before) noexcept;

// Round 190qh (D2-MX12, a LYNX extra): the same effect slot's LED on several selected inserts. `on` is the state the
// clicked slot takes; every target insert with an effect in the mixer slot `row` (FL's slot place, effectRows: an
// imported insert may have empty slots before its effects) takes it too (a locked slot keeps its state).
void setSlotEnabledOn (Song& song, const std::vector<int>& tracks, int row, bool on);
void toggleLockState (Song& song, int track);
// FL's effect-slot LED: Ctrl/Alt+click = "Solo/Unsolo" the slot (manual "Mute/Disable LED - The same as for the Mixer
// Track mute LEDs"): only this effect of the insert stays on; again on a soloed slot turns every effect of it on.
void soloSlot (Song& song, int track, int index);
// FL's Shift+click on the slot LED = "Lock/Unlock State" (round 190ld): a locked slot keeps its on/off state when
// another slot of the insert is soloed.
void toggleSlotLock (Song& song, int track, int index);
// "Reset selected track(s) routing": each insert sends only to the Master again, at full level.
void resetRouting (Song& song, const std::vector<int>& tracks);
// "Unroute tracks routed to the selected track(s)": the sends into them are removed (an insert left with no
// output goes to the Master). Returns how many sends were removed.
int unrouteInto (Song& song, const std::vector<int>& tracks);
// "Select › Tracks this one is routed to" / "Tracks routed to this one" (0 = Master counts as a destination).
std::vector<int> destinationsOf (const Song& song, int track);
std::vector<int> sourcesOf (const Song& song, int track);
// "Insert multiple...": `count` blank inserts at `at`; returns how many were inserted (the mixer may fill up).
int insertTracks (Song& song, int at, int count);
// How many more inserts the mixer can take (FL 2026: "You can add a maximum of N tracks", up to 500 inserts).
int roomForInserts (const Song& song) noexcept;
// FL 2026's checks of the two "how many" boxes (round 190gw; InsertMixerTrackMenuItemClick 0x129c990 / AddOneMixerTrackMenuClick
// 0x12a8bb0 Tag -2, both against 502 tracks = Master + 500 inserts + Current): "Insert multiple..." wants 1 to the room
// left, else "Please enter a number between 1 and <room>." (outOfRange); "Add multiple..." (`adding`) only refuses more
// than the room, "You can add a maximum of <room> tracks." (tooMany), and adds nothing for 0.
enum class InsertCheck { ok, outOfRange, tooMany };
InsertCheck checkInsertMultiple (const Song& song, int count, bool adding) noexcept;
// FL's "+" menu › "Increase number of tracks to..." (AddMixerTracksMenu Tag -1, AddOneMixerTrackMenuClick 0x12a8bb0;
// round 190fl): the box "Enter the number of mixer tracks" starts at the number of inserts; a number below it or above
// 500 is refused ("Track count must be between <inserts> and 500."), otherwise blank inserts are added at the end
// until the mixer has that many. `insertCount` = inserts without the Master.
int insertCount (const Song& song) noexcept;
bool validInsertCount (const Song& song, int wanted) noexcept;
// Adds the inserts at the end; returns how many were added (0 when `wanted` is not more than now or not valid).
int increaseInsertsTo (Song& song, int wanted);

// --- FL's mixer groups and docking (REA round 146a) -----------------------------------------------------
// The order the strips are shown in: the tracks docked left, then the middle ones, then those docked right (each block
// by number).
std::vector<int> displayOrder (const Song& song);
// The group of `track`: the run of tracks around it, in display order and in its dock block, from the nearest track with
// a separator (at or before it) up to the next separator. Inserts only (the Master is never part of a group).
std::vector<int> groupOf (const Song& song, int track);
// "Group › Create group": a separator on the first track of each run of `tracks` and on the track after it, so the
// selection becomes a group; the tracks without a colour take the colour of `current` (FL's FUN_012aa200).
void createGroup (Song& song, const std::vector<int>& tracks, int current);
// "Group › Auto color group": the tracks of `track`'s group take its colour. Returns how many changed.
int autoColorGroup (Song& song, int track);
// "Gradient color..." (FL's SetGradientColorMenuClick, REA_rodada177a §5): track k of the n selected tracks (in mixer
// order) takes from + (to - from) * floor (k * 256 / (n - 1)) / 256 on each of R, G and B, so the first gets `from` and the
// last gets `to`. Fewer than two tracks do nothing. Returns how many tracks changed.
std::uint32_t gradientColourStep (std::uint32_t from, std::uint32_t to, int k, int n) noexcept;
int gradientColour (Song& song, std::vector<int> tracks, std::uint32_t from, std::uint32_t to);
// "Assign to new Audio track(s)" (FL's AssignAudiotrackMenuClick, Tag 0; REA_rodada177a §6): each selected insert
// takes the first untouched Playlist track (no name, colour, mode or clip; FL scans tracks 1–500) as its audio track,
// named and coloured as the insert. FL skips an insert that a Playlist track already points at (any mode), or whose
// only channel already has an instrument track. Returns how many tracks were assigned.
int assignNewAudioTracks (Song& song, std::vector<int> inserts);
// "Unassign from Audio track(s)" (the same handler, Tag 1): the first audio track linked to each selected insert goes
// back to unassigned. Its name, colour and clips stay. Returns how many tracks changed.
int unassignAudioTracks (Song& song, std::vector<int> inserts);
// "Group › Separator" and "Layout › Dock to" for the selected tracks (inserts; the Master can be docked).
void setSeparator (Song& song, const std::vector<int>& tracks, bool on);
void dockTracks (Song& song, const std::vector<int>& tracks, MixerDock dock);

// --- Folded mixer groups (round 177a, LYNX's addition to FL's groups; REA_rodada177a §2) ---------------------------------
// A group can fold when it is set off by a separator (on its first strip or after its last) and holds 2+ inserts.
bool canFold (const Song& song, int track);
// The insert a group sums into: a member every other member sends only to (no Master route, no other send), the way
// "Create submix" makes it. -1 = not a summing group.
int groupBus (const Song& song, const std::vector<int>& group);
// How a strip is shown: normally, hidden (a member of a folded group) or as the slim tab of a folded group that has no
// bus (its first strip). A folded summing group shows only its bus strip.
enum class FoldShow : std::uint8_t { strip, hidden, tab };
std::vector<FoldShow> foldView (const Song& song); // one per mixer track (all `strip` when no group is folded)
// Folds / unfolds `track`'s group (the flag sits on its first strip). Returns the new state.
bool toggleFold (Song& song, int track);
bool isFolded (const Song& song, int track);
// Folds (or unfolds) every group that can fold. Returns how many changed.
int foldAll (Song& song, bool fold);

// --- Mixer groups that follow the Playlist (round 186c, pain point 4; LYNX's addition, FL has no link) -------------------
// The inserts of each Playlist track group (a header and its grouped tracks), in Playlist order: an audio track's mixer
// track, an instrument track's channel's mixer track (each insert once, in the first group that names it).
struct PlaylistGroupInserts
{
    std::vector<int> inserts;
    bool collapsed = false; // the header is collapsed
};
std::vector<PlaylistGroupInserts> playlistGroupInserts (const Song& song);
// The inserts linked to any Playlist track, in Playlist order (each once).
std::vector<int> playlistOrderInserts (const Song& song);
// "Mixer groups follow the Playlist": the separators and folds of the inserts linked to Playlist tracks mirror the
// Playlist's groups (a group of 2+ inserts that sit next to each other in one dock becomes a mixer group, folded when its
// header is collapsed); a closing separator may land on the insert after a group. Separators of the other inserts stay.
// Returns true when something changed.
bool followPlaylistGroups (Song& song);
bool followsPlaylistGroups (const Song& song); // nothing for followPlaylistGroups to change
// "Arrange inserts like the Playlist": the inserts linked to Playlist tracks move to the front (insert 1 on) in Playlist
// order, the others keep their order after them (everything that refers to an insert follows it), then
// followPlaylistGroups. Returns how many inserts changed place.
int arrangeLikePlaylist (Song& song);

// --- VCA faders (round 177a slice 3, LYNX's addition; REA_rodada177a §3) ---------------------------------------------
// The VCAs that act on `track`: those it is a member of and their parents, each once (indices into Song::vcas).
std::vector<int> vcasOf (const Song& song, int track);
// The VCAs' linear gain on `track` (1 when it is in none), from their fader positions.
float vcaGain (const Song& song, int track);
// True when a VCA acting on `track` is muted.
bool vcaMuted (const Song& song, int track);
// "New VCA from selected": a VCA (at unity) whose members are the selected inserts. Returns its index (-1: none).
int createVca (Song& song, const std::vector<int>& tracks, const std::string& name);
// Adds / removes inserts to / from VCA `vca`. Returns how many changed.
int assignToVca (Song& song, const std::vector<int>& tracks, int vca);
int removeFromVca (Song& song, const std::vector<int>& tracks, int vca);
// Deletes VCA `vca`: its members keep their faders; its children lose their parent; its automation loses its target.
bool deleteVca (Song& song, int vca);
// "Merge VCA into members" (undoable through the song edit): each member's fader (and its volume automation, when it
// has one) takes the VCA's gain, then the VCA goes back to unity. The sound does not change (within the faders' range).
bool mergeVcaIntoMembers (Song& song, int vca);
// Solo on a VCA: its members (and the inserts its child VCAs reach) are soloed with FL's solo rules (soloSelected).
std::vector<int> vcaReach (const Song& song, int vca);

// --- FL's mixer track menu › Routing (REA round 165f-mixer: FUN_012ac520 / FUN_012ac950) ------------------------------
enum class RouteKind
{
    route,         // a send at unity level (Master: the route to the Master)
    routeOnly,     // ... and the source stops sending anywhere else (Master included)
    sidechain,     // a level-0 send whose compressors / vocoders listen to the source (sidechainTo)
    sidechainOnly  // ... and the source stops sending anywhere else
};
// "Selected tracks to this track": every selected insert but `to` is routed into `to`. Returns how many were routed
// (sources that would make a cycle are skipped).
int routeSelectedTo (Song& song, const std::vector<int>& selected, int to, RouteKind kind);
// FL's route arrow under `to` (round 170b, REA FUN_012aa110): a plain click switches the route of EVERY selected insert
// to `to` to `on` (a new route starts at unity); Ctrl / Shift / Ctrl+Shift are routeOnly / sidechain / sidechainOnly
// for all of them (routeSelectedTo). Returns how many routes changed.
int switchSelectedRoute (Song& song, const std::vector<int>& selected, int to, bool on);
// "This track to selected tracks": `from` is routed into every selected track but itself (0 = the Master).
int routeToSelected (Song& song, int from, const std::vector<int>& selected, RouteKind kind);
// Round 190rx: the routes from each of `from` into each of `to` that can't be made because the sound of the target
// already reaches the source (a loop; Song::canRoute), as (from, to) pairs. Routes that exist, the source itself and
// the Master as a target are never in it.
std::vector<std::pair<int, int>> loopingRoutes (const Song& song, const std::vector<int>& from, const std::vector<int>& to);
// "Create submix...": the selected inserts are routed only into `to`; `to` is renamed "<name> master" (when `name` is
// not empty), the routed inserts take its colour and the unnamed ones (no name or "Insert n") the name; when they are
// contiguous in one dock they become a group (separators; `to` joins when it is next to them). Returns how many
// were routed.
int createSubmix (Song& song, const std::vector<int>& selected, int to, const std::string& name);
// True when `track`'s name is empty or the default "Insert <track>".
bool hasDefaultName (const Song& song, int track);

// --- FL's track latency (REA round 165f-mixer) ------------------------------------------------------------------------
// "Plugin delay compensation › Reset manual latency on all tracks". Returns how many tracks had one.
int resetManualLatency (Song& song);
// "Plugin delay compensation › Set for all tracks" (SetupPDCMenuClick 0x12a3830 → FUN_012a3880(1, 1), round 190fl): the
// same reset of every track's manual latency, without FL's warning box, then the compensation is worked out again
// from the plugins (LYNX does that on every change). Returns how many tracks had a manual latency.
int setPdcForAllTracks (Song& song);

// --- FL's "Select › Channels and playlist tracks routed to this track" (SelectLinkedMenuClick 0x129d110, round 190fl) --
// FL takes every selected insert (1…500): the Playlist tracks it selects are the audio tracks linked to one of them and
// the instrument tracks whose channel plays into one of them; the channels are those whose output is one of them.
std::vector<int> playlistTracksOn (const Song& song, const std::vector<int>& inserts);
std::vector<int> channelsOn (const Song& song, const std::vector<int>& inserts);

// All effects of the insert on or off (every slot's own switch).
void setAllEffectsEnabled (Song& song, int track, bool enabled);
bool anyEffectEnabled (const Song& song, int track) noexcept;

// FL's per-insert effects switch (round 190to, item 96: MixerTrack::effectsOn; the strip's "Enable effect slots / view
// editors" icon, the Effects panel's FX button, the Simple layout's chain bypass and the Playlist inserts' FX switch). Off,
// the whole chain is bypassed and each slot keeps its own switch (FL 2026 live check 190tm g04/g05).
bool effectsOn (const Song& song, int track) noexcept;
void setEffectsOn (Song& song, int track, bool on);
// whether the insert's effects play: the switch on and at least one slot on (the plug icon's orange)
bool effectsPlaying (const Song& song, int track) noexcept;
// For a format without the switch (.als, DAWproject, FL Studio Mobile, a copy for LYNX 0.1.32): every slot of an insert
// whose switch is off is switched off and the switch on again, so the file sounds as LYNX plays it (only the slots' own
// switches are lost). Returns the inserts it changed.
std::vector<int> foldEffectsSwitch (Song& song);
bool anyEffectsSwitchedOff (const Song& song) noexcept;

// --- FL's Disk recording (round 167a, REA_rodada167a §4 / §7) -------------------------------------------------------
// "Auto-create audio clip": what "Render armed / selected tracks to wave file(s)" puts in the project afterwards. Per file,
// as FL 2026 does [SHOT s28–s37; live check round 190ri]: a new audio clip channel named after the file (target "---", the
// Master), at the end of the Channel Rack, and, when the song was rendered, a clip of the whole file from `start` on the
// first Playlist track with no clip there (with clips on tracks 1 and 4: track 2, then 3; whatever the insert's number);
// the tracks keep their names. A render of the pattern (`onPlaylist` false) only adds the channel (the Picker shows it).
// Files with no frames are skipped. Returns how many files were added.
struct RenderedFile
{
    std::string path;
    double frames = 0.0, sampleRate = 0.0;
};
int placeRenderedFiles (Song& song, const std::vector<RenderedFile>& files, bool onPlaylist = true, std::int64_t start = 0);
// The first Playlist track with no clip from `start` to `end` that is not linked to an insert or a channel.
int firstTrackFreeIn (const Song& song, std::int64_t start, std::int64_t end) noexcept;
// FL's "Record <insert> to" default name (REA_rodada167a §7 [SHOT s20–s27]): "<project>_<yyyy-mm-dd hh-mm-ss>_<insert>"
// (as a take's name, safety::recordingName), the insert's own name or "Insert N".
std::string insertDisplayName (const Song& song, int track);
} // namespace lynx::mixerops
