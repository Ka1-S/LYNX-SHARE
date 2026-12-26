#pragma once

// ARA 2 hosting (round 190kx; core/AraLink.h has the what and why, core/AraRegions.h the model mapping).
//
// One AraHost per engine, made the first time a song has an audio clip channel edited in an ARA plugin (an engine that
// never sees one never makes it: no plugin, no document, no CPU). It keeps, per ARA plugin, one ARA document controller
// (JUCE's ARAHostDocumentController over Celemony's ARA SDK, third_party/ara) and the document's model objects, and per
// ARA channel one instance of the plugin bound to that document with the playback renderer, editor renderer and editor
// view roles. That instance plays the channel's regions in the rack (instrumentFor: the channel's instrument) and shows
// its editor (pluginOf). Message thread only, except the instruments' render().
//
// Without the ARA SDK (JUCE_PLUGINHOST_ARA 0) the class exists and does nothing: available() is false.

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "core/AraContent.h"
#include "core/AraLink.h"

namespace lynx
{
class Instrument;
class PluginHost;
struct ChannelDef;
struct SampleData;
struct Song;

class AraHost
{
public:
    using SampleProvider = std::function<std::shared_ptr<const SampleData> (const std::string& path)>;
    AraHost (PluginHost& plugins, SampleProvider samples);
    ~AraHost();

    // Whether this build hosts ARA (it was compiled with the ARA SDK)
    static bool available() noexcept;
    // The ARA plugins of the plugin list (VST3 with an ARA main factory, as the scan found them), by name
    static std::vector<juce::PluginDescription> araPlugins (PluginHost& plugins);
    static bool isAra (const juce::PluginDescription& d) noexcept;
    // Whether `instrument` is an ARA channel's instrument (made by instrumentFor)
    static bool isAraInstrument (const Instrument* instrument) noexcept;

    // Brings the documents in line with `song` (its ARA channels, their clips, the tempo): creates what is new, updates
    // what moved, removes what went. Round 190xk (gap S7): only what changed is sent (a song edit that moves no ARA clip
    // costs no plugin call), and region moves during a mouse gesture are held and sent together (at most four times a
    // second, all at the drop; flush sends them at once). The first time a document is made for a plugin, the song's archive of it
    // (Song::araDocuments) is given back to the plugin. Message thread, before the rack is built from `song`.
    void sync (const Song& song, double sampleRate);
    // A new project: every document and instance goes (the instruments still playing keep theirs until the rack drops
    // them). Message thread.
    void reset();
    // Round 190xk (gap S7): region moves held back during a gesture (a clip drag) go to the plugins now (a save, an
    // export and the plugin's editor call it themselves). Message thread.
    void flush();

    // The instrument of an ARA channel (the rack's factory; after sync). nullptr: the plugin is missing or failed (the
    // rack then plays the channel's clips as usual).
    std::shared_ptr<Instrument> instrumentFor (const ChannelDef& channel, double sampleRate);
    // The plugin instance of an ARA channel (its editor; nullptr: none). Message thread.
    juce::AudioPluginInstance* pluginOf (std::uint64_t channelUid);
    // The owner that keeps that instance alive (for a plugin window)
    std::shared_ptr<void> ownerOf (std::uint64_t channelUid);
    // Tells the plugin's editor which regions to show: the clips `clipUids` of the channel (empty: all of the channel's)
    void showInEditor (std::uint64_t channelUid, const std::vector<std::uint64_t>& clipUids = {});
    // Round 190oq (issue #243, an ARA insert): the editor of channel `editorChannel`'s instance shows every region of the
    // channels `channelUids` (one document: the plugin lists each channel as a track)
    void showChannelsInEditor (std::uint64_t editorChannel, const std::vector<std::uint64_t>& channelUids);

    // Every document as the plugin archives it now (for saving). Message thread.
    std::vector<AraDocumentArchive> archives();
    // Whether a plugin is still analysing audio (an export waits for it)
    bool analysing();
    // How many documents / bound instances exist now (tests, diagnostics)
    int documentCount() const;
    int instanceCount() const;
    // The plugin's own transport (Melodyne's play / stop / position, ARA's playback controller): called on the message
    // thread with 0 = start, 1 = stop, 2 = move to `seconds` on the timeline
    std::function<void (int request, double seconds)> onPlaybackRequest;
    // The last problem (a plugin that failed to load or has no ARA), for the UI; empty = none
    juce::String lastError() const { return error; }

    // Round 190xk (gap S7): what the host asked of the plugins so far (tests, --aratest's bench): ARA edit cycles,
    // playback regions made / changed / taken away, instances prepared again around a region set change, musical context
    // updates; syncs, syncs that found nothing to change, changes held back during a gesture and applied later; the time
    // spent in the plugins' model calls (ms)
    struct Stats
    {
        std::uint64_t syncs = 0, unchanged = 0, editCycles = 0, regionsMade = 0, regionsChanged = 0, regionsRemoved = 0,
                      reprepared = 0, contextUpdates = 0, heldBack = 0, appliedLater = 0;
        double modelMs = 0.0, longestMs = 0.0;
    };
    Stats stats() const;
    // A channel's playback regions as the plugin has them now (tests, the bench), by clip uid
    struct PlacedRegion
    {
        std::uint64_t clipUid = 0;
        double playStart = 0.0, playDuration = 0.0, sourceStart = 0.0, sourceDuration = 0.0;
    };
    std::vector<PlacedRegion> placedRegions (std::uint64_t channelUid) const;
    // Whether the user is in the middle of a mouse gesture (a clip drag): region moves are then batched. Empty = a mouse
    // button is down (tests and the bench set their own)
    std::function<bool()> gestureActive;

    // ---- round 190yd (ledger B12, core/AraContent.h) -----------------------------------------------------------------
    // Read back: the notes, key, tempo and chords the plugin has for the audio of clip `clipUid` of the channel (its
    // edits included); notes in timeline seconds. Empty when the plugin offers none. Message thread.
    ara::ReadBack readBack (std::uint64_t channelUid, std::uint64_t clipUid);
    // The same for the channel's whole audio (the audio modification; notes in source seconds), and for the unedited
    // source (the plugin's analysis)
    ara::ReadBack readBackChannel (std::uint64_t channelUid, bool unedited = false);
    // Whether the channel's audio holds edits made in the plugin (this session's, or a saved document whose notes differ
    // from the source's): "Stop editing" asks first then. Message thread.
    bool hasEdits (std::uint64_t channelUid);
    // Shared undo: the plugin's document changed. `undoable` = the user edited in its window (one undo step); false =
    // the archive the song keeps follows the plugin (after its analysis, or after the host's own edits). The engine
    // puts the archive into the song. Message thread (the heartbeat).
    std::function<void (const AraDocumentArchive& archive, bool undoable)> onDocumentChanged;
    // Analysis progress (the heartbeat, while a plugin analyses audio, and once with an empty list when it is done)
    struct Progress
    {
        std::uint64_t channelUid = 0;
        juce::String plugin, channel;
        float fraction = -1.0f; // 0..1; -1 = the plugin gives no number
    };
    std::vector<Progress> analysisProgress() const;
    std::function<void (const std::vector<Progress>&)> onAnalysisProgress;
    // What the plugin read of the song's key / chords (content readers it asked for), and archives given back into an
    // existing document (an undo / redo): tests and --aratest's probe
    struct ContentStats
    {
        int keyReads = 0, chordReads = 0, tempoReads = 0, barReads = 0, restores = 0, restoreFailures = 0, steps = 0, refreshes = 0;
    };
    ContentStats contentStats() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
    juce::String error;
};
// LYNX --aratest (engine/AraTest.cpp, round 190kx): the ARA hosting end to end with `pluginFile`; "OK" or "ERROR ..."
juce::String araSelfTest (const juce::File& pluginFile, const juce::File& audio, const juce::File& out, const juce::File& project,
                          const std::function<void (const juce::String&)>& log);
// LYNX --arawaittest (engine/AraTest.cpp, round 192e, issue #556): a plugin whose GUI thread waits for LYNX's message
// thread while its editor opens (Linux); "OK ..." or "ERROR ...", a freeze is written to `report` by a second thread
juce::String araWaitTest (const juce::File& pluginFile, const juce::File& report);
} // namespace lynx
