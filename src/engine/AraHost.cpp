// ARA 2 hosting (round 190kx): see AraHost.h, core/AraLink.h, core/AraRegions.h.
//
// Written from Celemony's ARA SDK 2.1 documentation (ARA_Library/html_docs: the model graph, "ARA2HowTo_Host1/2",
// "ARA2HowTo_Threads") and JUCE 8's ARA hosting classes (juce_ARAHosting.h). Rules it keeps:
//  - every model edit happens on the message thread between beginEditing / endEditing (ARAEditGuard);
//  - playback regions are added to or removed from a plugin instance's renderers only while that instance is not
//    prepared for playback: the instance is released (releaseResources) and prepared again around it, under its callback
//    lock, so the audio thread meanwhile renders silence for that channel (its render() only try-locks);
//  - plugin extension instances (our bound plugin instances) go before their document controller, and the model objects
//    before the document controller: everything that refers to a document controller holds it shared;
//  - the document's archive is given back after the model objects it describes exist again (same persistent ids), in the
//    same edit (restoreObjectsFromArchive, ARA 2.0 Final).

#include "engine/AraHost.h"
#include "engine/SafeText.h"

#include "core/AraBeat.h"
#include "core/AraRegions.h"
#include "core/Instruments.h"
#include "core/Song.h"
#include "engine/PluginHost.h"
#include "platform/Paths.h"

#include <algorithm>
#include <cstring>
#include <mutex>
#include <optional>
#include <set>

#if JUCE_LINUX
 #include <juce_events/native/juce_EventLoopInternal_linux.h>
 #include <poll.h>
#endif

#if JUCE_PLUGINHOST_ARA && (JUCE_PLUGINHOST_VST3 || JUCE_PLUGINHOST_AU) && (JUCE_MAC || JUCE_WINDOWS || JUCE_LINUX)
 #define LYNX_ARA 1
 #include <ARA_Library/Dispatch/ARAHostDispatch.h>
#else
 #define LYNX_ARA 0
#endif

namespace lynx
{
bool AraHost::isAra (const juce::PluginDescription& d) noexcept
{
#if LYNX_ARA
    return d.hasARAExtension;
#else
    juce::ignoreUnused (d);
    return false;
#endif
}

std::vector<juce::PluginDescription> AraHost::araPlugins (PluginHost& plugins)
{
    std::vector<juce::PluginDescription> out;
    for (const auto& d : plugins.getKnownPlugins().getTypes())
        if (isAra (d))
            out.push_back (d);
    std::sort (out.begin(), out.end(), [] (const auto& a, const auto& b) { return a.name.compareNatural (b.name) < 0; });
    return out;
}

#if ! LYNX_ARA
// ---- a build without the ARA SDK: nothing is hosted -----------------------------------------------------------------
struct AraHost::Impl
{
};
AraHost::AraHost (PluginHost&, SampleProvider) {}
AraHost::~AraHost() = default;
bool AraHost::available() noexcept { return false; }
bool AraHost::isAraInstrument (const Instrument*) noexcept { return false; }
void AraHost::sync (const Song&, double) {}
void AraHost::reset() {}
void AraHost::flush() {}
std::shared_ptr<Instrument> AraHost::instrumentFor (const ChannelDef&, double) { return nullptr; }
juce::AudioPluginInstance* AraHost::pluginOf (std::uint64_t) { return nullptr; }
std::shared_ptr<void> AraHost::ownerOf (std::uint64_t) { return nullptr; }
void AraHost::showInEditor (std::uint64_t, const std::vector<std::uint64_t>&) {}
void AraHost::showChannelsInEditor (std::uint64_t, const std::vector<std::uint64_t>&) {}
std::vector<AraDocumentArchive> AraHost::archives() { return {}; }
bool AraHost::analysing() { return false; }
int AraHost::documentCount() const { return 0; }
int AraHost::instanceCount() const { return 0; }
AraHost::Stats AraHost::stats() const { return {}; }
std::vector<AraHost::PlacedRegion> AraHost::placedRegions (std::uint64_t) const { return {}; }
ara::ReadBack AraHost::readBack (std::uint64_t, std::uint64_t) { return {}; }
ara::ReadBack AraHost::readBackChannel (std::uint64_t, bool) { return {}; }
bool AraHost::hasEdits (std::uint64_t) { return false; }
std::vector<AraHost::Progress> AraHost::analysisProgress() const { return {}; }
AraHost::ContentStats AraHost::contentStats() const { return {}; }
#else

namespace
{
namespace HM = juce::ARAHostModel;

// what the host did and why something failed, one line each, in the settings folder's ara.log (diagnostics; only written
// while ARA is in use)
void logLine (const juce::String& line)
{
    platform::settingsFile ("ara.log").appendText (juce::Time::getCurrentTime().toString (true, true, true, true) + " " + line + "\n");
}

// ---- what the host refs point to --------------------------------------------------------------------------------------
struct SourceData // an AudioSource's host ref: the sample it reads (immutable, shared with its readers)
{
    std::shared_ptr<const SampleData> sample;
    std::atomic<int> analysing { 0 }; // 1 while the plugin reports analysis in progress
    std::atomic<float> progress { -1.0f }; // round 190yd: the plugin's last progress value (0..1; -1 = none given)
};

struct Reader
{
    std::shared_ptr<const SampleData> sample;
    bool use64 = false;
};

struct ContentReader
{
    ARA::ARAContentType type {};
    std::vector<ARA::ARAContentTempoEntry> tempos;
    std::vector<ARA::ARAContentBarSignature> bars;
    // round 190yd (B12): the song's keys and the Chord lane (the names kept alive with the reader)
    std::vector<ARA::ARAContentKeySignature> keys;
    std::vector<ARA::ARAContentChord> chords;
    std::vector<std::string> names;
};

// ---- the host side interfaces ------------------------------------------------------------------------------------------
class AudioAccess final : public ARA::Host::AudioAccessControllerInterface
{
public:
    ARA::ARAAudioReaderHostRef createAudioReaderForSource (ARA::ARAAudioSourceHostRef source, bool use64BitSamples) noexcept override
    {
        auto* data = reinterpret_cast<SourceData*> (source);
        auto* reader = new Reader { data != nullptr ? data->sample : nullptr, use64BitSamples };
        return reinterpret_cast<ARA::ARAAudioReaderHostRef> (reader);
    }

    // Any thread (a plugin's analysis threads read at the same time): each reader reads its own immutable sample.
    bool readAudioSamples (ARA::ARAAudioReaderHostRef ref, ARA::ARASamplePosition position, ARA::ARASampleCount count,
                           void* const buffers[]) noexcept override
    {
        const auto* reader = reinterpret_cast<const Reader*> (ref);
        if (reader == nullptr || reader->sample == nullptr || count < 0 || position < 0)
            return false;
        const auto& s = *reader->sample;
        const auto frames = (ARA::ARASamplePosition) s.frames();
        const auto channels = s.isStereo() ? 2 : 1;
        const float* src[2] = { s.leftData(), s.rightData() };
        for (int ch = 0; ch < channels; ++ch)
        {
            for (ARA::ARASampleCount i = 0; i < count; ++i)
            {
                const auto at = position + i;
                const auto v = at < frames ? src[ch][at] : 0.0f;
                if (reader->use64)
                    static_cast<double*> (buffers[ch])[i] = (double) v;
                else
                    static_cast<float*> (buffers[ch])[i] = v;
            }
        }
        return true;
    }

    void destroyAudioReader (ARA::ARAAudioReaderHostRef ref) noexcept override { delete reinterpret_cast<Reader*> (ref); }
};

// An archive being read: its bytes and the document archive id it was written with (ARA wants it back: a plugin asks
// for it to check the archive's version; Melodyne reads it, so it must never be null)
struct ArchiveIn
{
    juce::MemoryBlock data;
    std::string archiveId;
};

class Archiving final : public ARA::Host::ArchivingControllerInterface
{
public:
    ARA::ARASize getArchiveSize (ARA::ARAArchiveReaderHostRef ref) noexcept override
    {
        return (ARA::ARASize) reinterpret_cast<const ArchiveIn*> (ref)->data.getSize();
    }
    bool readBytesFromArchive (ARA::ARAArchiveReaderHostRef ref, ARA::ARASize position, ARA::ARASize length, ARA::ARAByte buffer[]) noexcept override
    {
        const auto* block = &reinterpret_cast<const ArchiveIn*> (ref)->data;
        if (position + length > block->getSize())
            return false;
        std::memcpy (buffer, static_cast<const char*> (block->getData()) + position, length);
        return true;
    }
    bool writeBytesToArchive (ARA::ARAArchiveWriterHostRef ref, ARA::ARASize position, ARA::ARASize length, const ARA::ARAByte buffer[]) noexcept override
    {
        auto* out = reinterpret_cast<juce::MemoryOutputStream*> (ref);
        return out->setPosition ((juce::int64) position) && out->write (buffer, length);
    }
    void notifyDocumentArchivingProgress (float) noexcept override {}
    void notifyDocumentUnarchivingProgress (float) noexcept override {}
    ARA::ARAPersistentID getDocumentArchiveID (ARA::ARAArchiveReaderHostRef ref) noexcept override
    {
        return reinterpret_cast<const ArchiveIn*> (ref)->archiveId.c_str();
    }
};

// the song's tempo and meter, as the musical context's content (set by sync before the plugin reads it)
struct Timeline
{
    std::mutex lock;
    std::vector<ara::TempoEntry> tempos { { 0.0, 0.0 }, { 2.0, 4.0 } };
    std::vector<ara::BarSignature> bars { {} }; // (round 190oq: the song's time signature markers too)
    // round 190yd (B12): the song's keys and the Chord lane, as ARA key signatures / sheet chords (empty: not offered)
    std::vector<ara::KeySig> keys;
    std::vector<ara::SheetChord> chords;
    // what the plugin asked for (content readers made), for --aratest's probe
    std::atomic<int> keyReads { 0 }, chordReads { 0 }, tempoReads { 0 }, barReads { 0 };
};

class ContentAccess final : public ARA::Host::ContentAccessControllerInterface
{
public:
    explicit ContentAccess (std::shared_ptr<Timeline> t) : timeline (std::move (t)) {}

    bool isMusicalContextContentAvailable (ARA::ARAMusicalContextHostRef, ARA::ARAContentType type) noexcept override
    {
        if (type == ARA::kARAContentTypeTempoEntries || type == ARA::kARAContentTypeBarSignatures)
            return true;
        // round 190yd (B12): the key and the chords when the song names them
        const std::lock_guard<std::mutex> hold (timeline->lock);
        return (type == ARA::kARAContentTypeKeySignatures && ! timeline->keys.empty())
               || (type == ARA::kARAContentTypeSheetChords && ! timeline->chords.empty());
    }
    ARA::ARAContentGrade getMusicalContextContentGrade (ARA::ARAMusicalContextHostRef, ARA::ARAContentType) noexcept override
    {
        return ARA::kARAContentGradeApproved; // (the user's own tempo and meter)
    }
    ARA::ARAContentReaderHostRef createMusicalContextContentReader (ARA::ARAMusicalContextHostRef, ARA::ARAContentType type,
                                                                    const ARA::ARAContentTimeRange*) noexcept override
    {
        auto* r = new ContentReader();
        r->type = type;
        const std::lock_guard<std::mutex> hold (timeline->lock);
        if (type == ARA::kARAContentTypeTempoEntries)
        {
            ++timeline->tempoReads;
            for (const auto& e : timeline->tempos)
                r->tempos.push_back ({ e.seconds, e.quarters });
        }
        else if (type == ARA::kARAContentTypeBarSignatures)
        {
            ++timeline->barReads;
            for (const auto& b : timeline->bars)
                r->bars.push_back ({ b.numerator, b.denominator, b.quarters });
        }
        else if (type == ARA::kARAContentTypeKeySignatures) // (round 190yd)
        {
            ++timeline->keyReads;
            r->names.reserve (timeline->keys.size());
            for (const auto& k : timeline->keys)
            {
                ARA::ARAContentKeySignature e {};
                e.root = k.root;
                std::copy (k.intervals.begin(), k.intervals.end(), e.intervals);
                e.position = k.quarters;
                r->names.push_back (k.name);
                r->keys.push_back (e);
            }
            for (std::size_t i = 0; i < r->keys.size(); ++i)
                r->keys[i].name = r->names[i].empty() ? nullptr : r->names[i].c_str();
        }
        else if (type == ARA::kARAContentTypeSheetChords) // (round 190yd)
        {
            ++timeline->chordReads;
            r->names.reserve (timeline->chords.size());
            for (const auto& c : timeline->chords)
            {
                ARA::ARAContentChord e {};
                e.root = c.root;
                e.bass = c.bass;
                std::copy (c.intervals.begin(), c.intervals.end(), e.intervals);
                e.position = c.quarters;
                r->names.push_back (c.name);
                r->chords.push_back (e);
            }
            for (std::size_t i = 0; i < r->chords.size(); ++i)
                r->chords[i].name = r->names[i].empty() ? nullptr : r->names[i].c_str();
        }
        return reinterpret_cast<ARA::ARAContentReaderHostRef> (r);
    }
    bool isAudioSourceContentAvailable (ARA::ARAAudioSourceHostRef, ARA::ARAContentType) noexcept override { return false; }
    ARA::ARAContentGrade getAudioSourceContentGrade (ARA::ARAAudioSourceHostRef, ARA::ARAContentType) noexcept override { return ARA::kARAContentGradeInitial; }
    ARA::ARAContentReaderHostRef createAudioSourceContentReader (ARA::ARAAudioSourceHostRef, ARA::ARAContentType, const ARA::ARAContentTimeRange*) noexcept override
    {
        return nullptr;
    }
    ARA::ARAInt32 getContentReaderEventCount (ARA::ARAContentReaderHostRef ref) noexcept override
    {
        const auto* r = reinterpret_cast<const ContentReader*> (ref);
        if (r == nullptr)
            return 0;
        switch (r->type)
        {
            case ARA::kARAContentTypeTempoEntries: return (ARA::ARAInt32) r->tempos.size();
            case ARA::kARAContentTypeBarSignatures: return (ARA::ARAInt32) r->bars.size();
            case ARA::kARAContentTypeKeySignatures: return (ARA::ARAInt32) r->keys.size();
            case ARA::kARAContentTypeSheetChords: return (ARA::ARAInt32) r->chords.size();
            default: return 0;
        }
    }
    const void* getContentReaderDataForEvent (ARA::ARAContentReaderHostRef ref, ARA::ARAInt32 index) noexcept override
    {
        const auto* r = reinterpret_cast<const ContentReader*> (ref);
        if (r == nullptr || index < 0)
            return nullptr;
        const auto at = (std::size_t) index;
        switch (r->type)
        {
            case ARA::kARAContentTypeTempoEntries: return at < r->tempos.size() ? &r->tempos[at] : nullptr;
            case ARA::kARAContentTypeBarSignatures: return at < r->bars.size() ? &r->bars[at] : nullptr;
            case ARA::kARAContentTypeKeySignatures: return at < r->keys.size() ? (const void*) &r->keys[at] : nullptr;
            case ARA::kARAContentTypeSheetChords: return at < r->chords.size() ? (const void*) &r->chords[at] : nullptr;
            default: return nullptr;
        }
    }
    void destroyContentReader (ARA::ARAContentReaderHostRef ref) noexcept override { delete reinterpret_cast<ContentReader*> (ref); }

private:
    std::shared_ptr<Timeline> timeline;
};

class ModelUpdates final : public ARA::Host::ModelUpdateControllerInterface
{
public:
    void notifyAudioSourceAnalysisProgress (ARA::ARAAudioSourceHostRef ref, ARA::ARAAnalysisProgressState state, float value) noexcept override
    {
        if (auto* data = reinterpret_cast<SourceData*> (ref))
        {
            data->analysing.store (state == ARA::kARAAnalysisProgressCompleted ? 0 : 1, std::memory_order_relaxed);
            // round 190yd (B12): the progress shown while it analyses
            data->progress.store (state == ARA::kARAAnalysisProgressCompleted ? 1.0f : std::clamp (value, 0.0f, 1.0f), std::memory_order_relaxed);
        }
    }
    void notifyAudioSourceContentChanged (ARA::ARAAudioSourceHostRef, const ARA::ARAContentTimeRange*, ARA::ContentUpdateScopes) noexcept override {}
    void notifyAudioModificationContentChanged (ARA::ARAAudioModificationHostRef ref, const ARA::ARAContentTimeRange*, ARA::ContentUpdateScopes) noexcept override
    {
        edits.fetch_add (1, std::memory_order_relaxed);
        changed.insert (ref); // (round 190yd: which channel's audio; message thread, inside notifyModelUpdates)
    }
    void notifyPlaybackRegionContentChanged (ARA::ARAPlaybackRegionHostRef, const ARA::ARAContentTimeRange*, ARA::ContentUpdateScopes) noexcept override {}
    std::atomic<std::uint64_t> edits { 0 };
    std::set<ARA::ARAAudioModificationHostRef> changed; // (round 190yd) since the host last looked
};

class Playback final : public ARA::Host::PlaybackControllerInterface
{
public:
    explicit Playback (std::function<void (int, double)>* hook) : request (hook) {}
    void requestStartPlayback() noexcept override { post (0, 0.0); }
    void requestStopPlayback() noexcept override { post (1, 0.0); }
    void requestSetPlaybackPosition (ARA::ARATimePosition seconds) noexcept override { post (2, seconds); }
    void requestSetCycleRange (ARA::ARATimePosition, ARA::ARATimeDuration) noexcept override {}
    void requestEnableCycle (bool) noexcept override {}

private:
    void post (int what, double seconds)
    {
        auto* hook = request;
        juce::MessageManager::callAsync ([alive = alive, hook, what, seconds] {
            if (*alive && hook != nullptr && *hook)
                (*hook) (what, seconds);
        });
    }

public:
    std::function<void (int, double)>* request = nullptr;
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
};

// ---- the document controller, shared by everything that refers to it ---------------------------------------------------
// It also keeps the plugin's module loaded until the controller is gone: the ARA factory is released (uninitialised,
// its COM object released) after the controller, by code in the plugin's module, which unloads with its last instance.
// So the instance the factory was taken from stays, unbound and never processed, until then (round 190kx: without it,
// the last channel's instance going first unloaded Melodyne's module and the factory's release crashed).
struct Controller
{
    std::unique_ptr<juce::AudioPluginInstance> keeper;
    std::unique_ptr<juce::ARAHostDocumentController> dc;
    ARA::Host::DocumentController& get() const { return dc->getDocumentController(); }
    std::shared_ptr<bool> playbackAlive;
    ~Controller()
    {
        if (playbackAlive != nullptr)
            *playbackAlive = false;
        dc.reset();     // (the document controller and, with it, the factory)
        keeper.reset(); // (then the module may unload)
    }
};

// One bound plugin instance (an ARA channel's): the channel's instrument renders with it, its window shows its editor.
// It keeps the document controller alive until it is gone itself.
struct Binding;

// Round 190oq (issue #243): an ARA instance's play head. The song's (engine/PluginHost.cpp), with the timeline's seconds
// taken from the tempo map when the tempo moves, so the plugin's playback renderer finds its regions where they were
// placed (ARA regions are in timeline seconds). At a constant tempo it says exactly what the song's play head says.
class AraPlayHead final : public juce::AudioPlayHead
{
public:
    explicit AraPlayHead (const Binding& b) : binding (b) {}
    juce::Optional<PositionInfo> getPosition() const override;

private:
    const Binding& binding;
};

struct Binding
{
    // (the timeline's map, read by the play head on the audio thread inside the plugin's process call: replaced only
    // under the plugin's callback lock)
    std::shared_ptr<const ara::TimeMap> map;
    // round 190wp (GAP-ARA-05 / 06): the clips' gain and fades, applied to what the plugin plays (replaced only under
    // the plugin's callback lock, like the map)
    std::shared_ptr<const ara::ClipLevels> levels;
    AraPlayHead playHead { *this };
    std::shared_ptr<Controller> controller;
    std::unique_ptr<juce::AudioPluginInstance> plugin;
    HM::PlaybackRendererInterface playback;
    HM::EditorRendererInterface editor;
    const ARA::ARAPlugInExtensionInstance* raw = nullptr;
    double sampleRate = 0.0;
    std::atomic<bool> crashed { false };
    std::atomic<bool> ready { false }; // prepared for playback (false while its regions change)
    std::atomic<bool> editorOpen { false }; // its editor is open (the heartbeat looks, on the message thread)
    std::string name;

    ~Binding()
    {
        // the renderers' registries first (they remove their regions from the instance), then the instance, then (with
        // the last reference) the document controller
        ready = false;
        if (plugin != nullptr)
            plugin->releaseResources();
        playback = {};
        editor = {};
        plugin.reset();
    }

    // Region set changes: the instance unprepared around `fn`, the audio thread kept out by the callback lock
    template <typename Fn>
    void unprepared (Fn&& fn)
    {
        const juce::ScopedLock hold (plugin->getCallbackLock());
        ready = false;
        plugin->releaseResources();
        fn();
        preparePlugin (*plugin, sampleRate, PluginHost::maxBlockSize);
        ready = true;
    }
};

juce::Optional<juce::AudioPlayHead::PositionInfo> AraPlayHead::getPosition() const
{
    auto info = songPlayHead().getPosition();
    const auto* map = binding.map.get();
    if (! info.hasValue() || map == nullptr || map->constant())
        return info;
    if (const auto quarters = info->getPpqPosition())
    {
        const auto seconds = map->secondsAt (*quarters * (double) ppq);
        const auto rate = hostTimeline().sampleRate.load (std::memory_order_relaxed);
        info->setTimeInSeconds (seconds);
        info->setTimeInSamples ((juce::int64) std::llround (seconds * rate));
    }
    return info;
}

// The channel's instrument: the bound instance's playback renderer, played from the song's timeline (the play head).
class AraInstrument final : public Instrument
{
public:
    explicit AraInstrument (std::shared_ptr<Binding> b) : binding (std::move (b))
    {
        buffer.setSize (juce::jmax (2, binding->plugin->getTotalNumOutputChannels(), binding->plugin->getTotalNumInputChannels()),
                        PluginHost::maxBlockSize);
        midi.ensureSize (64);
    }

    void prepare (double) noexcept override {}
    void noteOn (int, float) noexcept override {}   // (the clips' notes: the plugin plays its regions by itself)
    void noteOff (int) noexcept override {}
    void allNotesOff() noexcept override {}
    std::uint8_t transportNeeds() const noexcept override { return transportNone; } // (round 190zj: reads no transport call)
    // Rendered while the song plays, or while its editor is open (it previews the notes clicked there); otherwise idle: a
    // stopped song with ARA channels costs no plugin calls (round 190kx: +3.4 % of a core with Melodyne before)
    bool idle() const noexcept override
    {
        return ! hostTimeline().playing.load (std::memory_order_relaxed) && ! binding->editorOpen.load (std::memory_order_relaxed);
    }
    int latencySamples() const noexcept override { return binding->plugin->getLatencySamples(); }
    void transportReset() noexcept override {}

    void render (float* left, float* right, int n, float gl, float gr) noexcept override
    {
        const auto offset = clock.start (hostTimeline().chunk.load (std::memory_order_relaxed));
        clock.advance (n);
        if (n <= 0 || binding->crashed.load (std::memory_order_relaxed))
            return;
        auto& plugin = *binding->plugin;
        const juce::CriticalSection::ScopedTryLockType lock (plugin.getCallbackLock());
        if (! lock.isLocked() || ! binding->ready.load (std::memory_order_acquire))
            return; // (its regions are being changed: silent for this block)
        // (an audio clip plays its file at unity at FL's default channel volume, as the channel's sampler does:
        // core/Instruments.cpp audioClipUnity)
        static const float unity = 1.0f / channelGain (audioClipUnityVolume);
        gl *= unity;
        gr *= unity;
        for (int at = 0; at < n;)
        {
            const auto count = juce::jmin (n - at, buffer.getNumSamples());
            juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), count);
            view.clear();
            midi.clear();
            setHostBlockOffset (offset + at);
            const auto code = processGuarded (plugin, view, midi, binding->crashed, binding->name);
            setHostBlockOffset (0);
            if (code != 0)
                return;
            const auto* l = view.getReadPointer (0);
            const auto* r = view.getNumChannels() > 1 && plugin.getTotalNumOutputChannels() > 1 ? view.getReadPointer (1) : l;
            // round 190wp: the clips' gain and fades on the plugin's output, at the timeline's seconds of each sample
            // (while the song plays; the editor's previews keep the plugin's level)
            const auto* levels = binding->levels.get();
            std::optional<double> t0;
            if (levels != nullptr && levels->any && hostTimeline().playing.load (std::memory_order_relaxed))
            {
                setHostBlockOffset (offset + at);
                if (const auto pos = binding->playHead.getPosition(); pos.hasValue() && pos->getTimeInSeconds().hasValue())
                    t0 = *pos->getTimeInSeconds();
                setHostBlockOffset (0);
            }
            if (t0.has_value())
            {
                const auto step = 1.0 / juce::jmax (1.0, binding->sampleRate);
                for (int i = 0; i < count; ++i)
                {
                    const auto g = levels->at (*t0 + (double) i * step);
                    left[at + i] += l[i] * gl * g;
                    right[at + i] += r[i] * gr * g;
                }
            }
            else
                for (int i = 0; i < count; ++i)
                {
                    left[at + i] += l[i] * gl;
                    right[at + i] += r[i] * gr;
                }
            at += count;
        }
    }

    std::shared_ptr<Binding> binding;

private:
    juce::AudioBuffer<float> buffer;
    juce::MidiBuffer midi;
    HostBlockClock clock;
};

// One ARA channel's model objects
struct Chan
{
    std::uint64_t uid = 0;
    std::string path;
    std::unique_ptr<SourceData> data;
    std::unique_ptr<HM::AudioSource> source;
    std::unique_ptr<HM::AudioModification> modification;
    std::unique_ptr<HM::RegionSequence> sequence;
    std::map<std::uint64_t, std::unique_ptr<HM::PlaybackRegion>> regions; // by clip uid
    std::map<std::uint64_t, ara::Region> placed;
    std::shared_ptr<const ara::ClipLevels> levels; // (round 190wp: handed to its binding)
    std::shared_ptr<Binding> binding;
    std::shared_ptr<Instrument> instrument; // (the same one for every rack build)
    std::string name;
    int order = 0;
    bool stretchOk = false; // the plugin time-stretches (ARA transformation flag)
    bool seen = false;      // (sync's mark)
    // round 190yd (B12): the user edited this channel's audio in the plugin (this session); its state came from an archive
    bool userEdited = false, restored = false;
};

// One plugin's document
struct Doc
{
    std::string pluginId;
    juce::PluginDescription description;
    std::shared_ptr<Controller> controller;
    std::shared_ptr<Timeline> timeline;
    std::shared_ptr<const ara::TimeMap> map = std::make_shared<const ara::TimeMap> (ara::timeMap (Song::makeDefault()));
    std::unique_ptr<HM::MusicalContext> context;
    std::map<std::uint64_t, std::unique_ptr<Chan>> channels;
    ModelUpdates* updates = nullptr; // (owned by the controller)
    ARA::ARAPlaybackTransformationFlags transformations = 0;
    std::vector<ARA::ARAContentType> analyzeable; // what the plugin analyses (its factory says)
    std::string archiveId;                         // the factory's document archive id (what its archives are written as)
    // round 190yd (B12, shared undo): the archive (base64) the document holds as far as the song knows (the song's
    // Song::araDocuments entry equals it; a different one there = an undo / redo: given back to the plugin), the first
    // one after the analysis (what a song without an entry means), and when to take the next one
    std::string lastArchive, baseline;
    ara::EditWatch watch;

    ~Doc()
    {
        // (the plugin's transport requests stop here: the controller may outlive the host, held by a playing instance)
        if (controller != nullptr && controller->playbackAlive != nullptr)
            *controller->playbackAlive = false;
        // the model objects before the controller (the bindings, held by the rack too, keep it as long as they live)
        if (controller != nullptr && controller->dc != nullptr)
        {
            const juce::ARAEditGuard guard (controller->get());
            for (auto& [uid, c] : channels)
            {
                if (c->binding != nullptr)
                    c->binding->unprepared ([&c] { c->regions.clear(); });
                c->regions.clear();
                c->sequence.reset();
                c->modification.reset();
                c->source.reset();
            }
            context.reset();
        }
        channels.clear();
    }
};

ARA::ARAPlaybackRegionProperties regionProps (const ara::Region& r, const Doc& doc, const Chan& c, const char* name)
{
    auto p = HM::PlaybackRegion::getEmptyProperties();
    const auto stretch = r.stretched() && c.stretchOk;
    p.transformationFlags = stretch ? ARA::kARAPlaybackTransformationTimestretch : ARA::kARAPlaybackTransformationNoChanges;
    p.startInModificationTime = r.sourceStart;
    p.durationInModificationTime = stretch ? r.sourceDuration : r.playDuration;
    p.startInPlaybackTime = r.playStart;
    p.durationInPlaybackTime = r.playDuration;
    p.musicalContextRef = doc.context->getPluginRef();
    p.regionSequenceRef = c.sequence->getPluginRef();
    p.name = name;
    p.color = nullptr;
    return p;
}

// Round 190xk (gap S7): what the documents should hold, worked out from the song without a call into any plugin. sync
// compares it with what the plugins have and tells them only what changed; region moves during a gesture wait (Plan kept)
struct ChanPlan
{
    std::uint64_t uid = 0;
    std::string path, name;
    std::vector<ara::Region> regions; // (not yet cut to the sample: its length is known once it is loaded)
    // round 190wp (GAP-ARA-05 / 06): the clips' gain and fades (the plan's own map is not shared yet: the document's
    // map goes in when they reach a binding; rollup 190yj port onto 190xk / 190yd's plan)
    std::shared_ptr<const ara::ClipLevels> levels;
};
struct DocPlan
{
    std::string pluginId;
    juce::String pluginName; // (for a message when it is not installed)
    std::vector<ChanPlan> channels;
};
struct Plan
{
    ara::TimeMap map;
    std::vector<ara::TempoEntry> tempos;
    std::vector<ara::BarSignature> bars;
    std::vector<DocPlan> docs;
    // round 190yd (B12): the song's keys and Chord lane for the musical context, and its document archives (shared undo:
    // one that differs from what a document holds is given back to the plugin)
    std::vector<ara::KeySig> keys;
    std::vector<ara::SheetChord> chords;
    std::map<std::string, AraDocumentArchive> archives;
};

// ARA wants a PlugInExtensionInstance's raw pointer for the editor view (JUCE's wrapper keeps it private and holds
// nothing else)
const ARA::ARAPlugInExtensionInstance* rawOf (const HM::PlugInExtensionInstance& e)
{
    static_assert (sizeof (HM::PlugInExtensionInstance) == sizeof (const ARA::ARAPlugInExtensionInstance*));
    static_assert (std::is_trivially_copyable_v<HM::PlugInExtensionInstance>);
    const ARA::ARAPlugInExtensionInstance* raw = nullptr;
    std::memcpy (&raw, &e, sizeof (raw));
    return raw;
}
} // namespace

struct AraHost::Impl : private juce::Timer
{
    // The model's heartbeat (ARA: the host calls notifyModelUpdates on the message thread for the plugin to report its
    // analysis and edits), 10 times a second while a document exists, and whether any source is still being analysed
    void timerCallback() override
    {
        if (docs.empty())
        {
            stopTimer();
            busy = false;
            return;
        }
        if (! mayCall())
            return; // (the next beat looks again)
        busy = poll();
        watchEdits();     // (round 190yd: shared undo)
        reportProgress(); // (round 190yd: analysis progress)
    }
    // Round 192e (issue #556): whether the heartbeat may call the plugins now (core/AraBeat.h). Only Linux has plugins whose
    // GUI thread is another process's (Windows plugins behind a bridge); elsewhere it is this thread.
    bool mayCall()
    {
#if JUCE_LINUX
        std::uint64_t editors = 0;
        for (auto& [id, doc] : docs)
            for (auto& [uid, c] : doc->channels)
                if (c->binding != nullptr && c->binding->plugin != nullptr)
                    if (const auto* e = c->binding->plugin->getActiveEditor())
                        for (const auto part : { (std::uint64_t) reinterpret_cast<std::uintptr_t> (e), (std::uint64_t) e->getWidth(), (std::uint64_t) e->getHeight() })
                            editors = (editors ^ part) * 1099511628211ull + 1;
        const auto mouse = editors != 0 && juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown();
        std::vector<pollfd> sources;
        for (const auto fd : juce::LinuxEventLoopInternal::getRegisteredFds())
            sources.push_back ({ fd, POLLIN, 0 });
        const auto waiting = ::poll (sources.data(), (nfds_t) sources.size(), 0) > 0;
        return gate.open (editors, mouse, waiting, juce::Time::getMillisecondCounterHiRes());
#else
        return true;
#endif
    }
    ara::BeatGate gate;
    bool poll()
    {
        bool any = false;
        for (auto& [id, doc] : docs)
        {
            auto& dc = doc->controller->get();
            dc.notifyModelUpdates();
            for (auto& [uid, c] : doc->channels)
            {
                if (c->binding != nullptr)
                    c->binding->editorOpen.store (c->binding->plugin->getActiveEditor() != nullptr, std::memory_order_relaxed);
                if (c->source == nullptr || c->data == nullptr)
                    continue;
                if (c->regions.empty()) // (round 190wp: nothing of it plays, nothing to wait for)
                {
                    c->data->analysing.store (0, std::memory_order_relaxed);
                    continue;
                }
                bool incomplete = false;
                for (const auto type : doc->analyzeable)
                    incomplete = incomplete || dc.isAudioSourceContentAnalysisIncomplete (c->source->getPluginRef(), type);
                c->data->analysing.store (incomplete ? 1 : 0, std::memory_order_relaxed);
                any = any || incomplete;
            }
        }
        return any;
    }
    void heartbeat()
    {
        if (! docs.empty() && ! isTimerRunning())
            startTimerHz (10);
    }
    std::atomic<bool> busy { false };

    PluginHost& plugins;
    SampleProvider samples;
    std::function<void (int, double)>* playbackHook = nullptr;
    std::map<std::string, std::unique_ptr<Doc>> docs; // by plugin id
    std::set<std::string> failed;                     // plugin ids that could not be hosted (not tried again)
    std::vector<AraDocumentArchive> pendingArchives;  // the song's archives, for documents not made yet
    double sampleRate = 44100.0;
    juce::String error;
    AraHost::Stats stats; // (round 190xk)

    Impl (PluginHost& p, SampleProvider s) : plugins (p), samples (std::move (s)) {}

    std::unique_ptr<juce::AudioPluginInstance> createInstance (const juce::PluginDescription& d, juce::String& why)
    {
        // (round 190zo: under the crash guard, as PluginHost::createInstance; a plugin that throws or faults is switched off)
        auto instance = createRightInstanceGuarded (plugins.getFormats(), d, sampleRate, PluginHost::maxBlockSize, why);
        if (instance == nullptr && why.isEmpty())
            why = "could not be loaded";
        return instance;
    }

    // (takes `first`: the instance the factory comes from stays with the controller, see Controller)
    Doc* docFor (const std::string& pluginId, const juce::PluginDescription& d, std::unique_ptr<juce::AudioPluginInstance>& first)
    {
        if (auto it = docs.find (pluginId); it != docs.end())
            return it->second.get();
        juce::ARAFactoryWrapper factory;
        juce::createARAFactoryAsync (*first, [&factory] (juce::ARAFactoryWrapper f) { factory = std::move (f); });
        if (factory.get() == nullptr)
        {
            error = d.name + ": no ARA";
            return nullptr;
        }
        auto doc = std::make_unique<Doc>();
        doc->pluginId = pluginId;
        doc->description = d;
        doc->timeline = std::make_shared<Timeline>();
        doc->transformations = factory.get()->supportedPlaybackTransformationFlags;
        if (factory.get()->documentArchiveID != nullptr)
            doc->archiveId = factory.get()->documentArchiveID;
        for (ARA::ARASize k = 0; k < factory.get()->analyzeableContentTypesCount; ++k)
            doc->analyzeable.push_back (factory.get()->analyzeableContentTypes[k]);
        auto updates = std::make_unique<ModelUpdates>();
        doc->updates = updates.get();
        auto playback = std::make_unique<Playback> (playbackHook);
        auto alive = playback->alive;
        doc->controller = std::make_shared<Controller>();
        doc->controller->keeper = std::move (first);
        doc->controller->playbackAlive = alive;
        doc->controller->dc = juce::ARAHostDocumentController::create (std::move (factory), "LYNX", std::make_unique<AudioAccess>(),
                                                                         std::make_unique<Archiving>(),
                                                                         std::make_unique<ContentAccess> (doc->timeline), std::move (updates),
                                                                         std::move (playback));
        if (doc->controller->dc == nullptr)
        {
            error = d.name + ": its ARA document could not be made";
            return nullptr;
        }
        {
            auto props = HM::MusicalContext::getEmptyProperties();
            props.name = "LYNX";
            props.orderIndex = 0;
            props.color = nullptr;
            doc->context = std::make_unique<HM::MusicalContext> (reinterpret_cast<ARA::ARAMusicalContextHostRef> (doc.get()), doc->controller->get(), props);
        }
        auto* raw = doc.get();
        docs[pluginId] = std::move (doc);
        return raw;
    }

    // round 190oq (issue #243): the tempo map (tempo entries) and the time signature markers (bar signatures), and the
    // map the instances' play heads use
    void setTimeline (Doc& doc, const Plan& plan)
    {
        bool changed = false, harmonies = false;
        const auto mapChanged = ! (plan.map == *doc.map);
        if (mapChanged)
            doc.map = std::make_shared<const ara::TimeMap> (plan.map);
        {
            const std::lock_guard<std::mutex> hold (doc.timeline->lock);
            changed = plan.tempos != doc.timeline->tempos || plan.bars != doc.timeline->bars;
            harmonies = plan.keys != doc.timeline->keys || plan.chords != doc.timeline->chords; // (round 190yd)
            doc.timeline->tempos = plan.tempos;
            doc.timeline->bars = plan.bars;
            doc.timeline->keys = plan.keys;
            doc.timeline->chords = plan.chords;
        }
        if (changed || harmonies)
            ++stats.contextUpdates;
        if (changed || harmonies)
        {
            auto scopes = ARA::ContentUpdateScopes::nothingIsAffected();
            if (changed)
                scopes += ARA::ContentUpdateScopes::timelineIsAffected();
            if (harmonies)
                scopes += ARA::ContentUpdateScopes::harmoniesAreAffected();
            doc.controller->get().updateMusicalContextContent (doc.context->getPluginRef(), nullptr, scopes);
        }
        if (mapChanged)
            for (auto& [uid, c] : doc.channels)
                if (c->binding != nullptr && c->binding->plugin != nullptr)
                {
                    const juce::ScopedLock hold (c->binding->plugin->getCallbackLock());
                    c->binding->map = doc.map;
                }
    }

    bool sameTimeline (Doc& doc, const Plan& plan)
    {
        if (! (plan.map == *doc.map))
            return false;
        const std::lock_guard<std::mutex> hold (doc.timeline->lock);
        return plan.tempos == doc.timeline->tempos && plan.bars == doc.timeline->bars && plan.keys == doc.timeline->keys
               && plan.chords == doc.timeline->chords;
    }

    // ---- round 190yd (B12): shared undo, read back, progress -------------------------------------------------------
    std::function<void (const AraDocumentArchive&, bool)>* documentHook = nullptr;
    std::function<void (const std::vector<AraHost::Progress>&)>* progressHook = nullptr;
    AraHost::ContentStats content;
    bool reportedBusy = false;
    bool keepsArchives() const { return documentHook != nullptr && *documentHook; }

    // Whether the song's archive of `doc` differs from what the document holds (an undo / redo moved it): `archive` gets
    // the one to give back (a song without an entry: the first archive after the analysis). Only for an engine that keeps
    // the song's archives in step (onDocumentChanged set); elsewhere the archive is read once, when the document is made.
    bool restoreDue (const Doc& doc, const Plan& plan, std::string& archive, std::string& archiveId) const
    {
        if (! keepsArchives())
            return false;
        if (auto it = plan.archives.find (doc.pluginId); it != plan.archives.end())
        {
            if (it->second.archive.empty() || it->second.archive == doc.lastArchive)
                return false;
            archive = it->second.archive;
            archiveId = it->second.archiveId.empty() ? doc.archiveId : it->second.archiveId;
            return true;
        }
        if (! doc.baseline.empty() && doc.lastArchive != doc.baseline)
        {
            archive = doc.baseline;
            archiveId = doc.archiveId;
            return true;
        }
        return false;
    }

    // Gives the archive `base64` back to the document: every object of it, or `filter`'s (ARA 2: importing into an
    // existing document). `inEdit`: the caller's edit is open; else one of its own.
    bool restoreInto (Doc& doc, const std::string& base64, const std::string& archiveId, const ARA::ARARestoreObjectsFilter* filter, bool inEdit)
    {
        juce::MemoryOutputStream decoded;
        if (! juce::Base64::convertFromBase64 (decoded, lynx::utf8text::toJuce (base64)))
            return false;
        ArchiveIn block;
        block.data = juce::MemoryBlock (decoded.getData(), decoded.getDataSize());
        block.archiveId = ! archiveId.empty() ? archiveId : doc.archiveId;
        auto& dc = doc.controller->get();
        if (inEdit)
            return dc.restoreObjectsFromArchive (reinterpret_cast<ARA::ARAArchiveReaderHostRef> (&block), filter);
        const juce::ARAEditGuard guard (dc);
        ++stats.editCycles;
        return dc.restoreObjectsFromArchive (reinterpret_cast<ARA::ARAArchiveReaderHostRef> (&block), filter);
    }

    // The document as the plugin archives it now (base64; empty: it failed)
    std::string storeArchive (Doc& doc)
    {
        juce::MemoryOutputStream stream;
        if (! doc.controller->get().storeObjectsToArchive (reinterpret_cast<ARA::ARAArchiveWriterHostRef> (&stream), nullptr))
            return {};
        return juce::Base64::toBase64 (stream.getData(), stream.getDataSize()).toStdString();
    }

    // After the host's own edit of a document: the plugin's follow-up notifications are taken now and are not the user's
    // (ARA: "call notifyModelUpdates() right after endEditing" so they belong to the same step)
    void absorb (Doc& doc)
    {
        doc.controller->get().notifyModelUpdates();
        doc.watch.absorb (doc.updates->edits.load (std::memory_order_relaxed));
        doc.updates->changed.clear();
    }

    // The heartbeat's part of the shared undo: the user's edits in a plugin's window become undo steps (EditWatch)
    std::map<std::string, std::set<ARA::ARAAudioModificationHostRef>> pendingChanged;
    void watchEdits()
    {
        if (! keepsArchives())
            return;
        const auto now = juce::Time::getMillisecondCounterHiRes();
        const auto mouse = juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown();
        for (auto& [id, doc] : docs)
        {
            bool analysing = false, editor = false;
            for (auto& [uid, c] : doc->channels)
            {
                analysing = analysing || (c->data != nullptr && c->data->analysing.load (std::memory_order_relaxed) != 0);
                editor = editor || (c->binding != nullptr && c->binding->editorOpen.load (std::memory_order_relaxed));
            }
            auto& changed = pendingChanged[id];
            changed.insert (doc->updates->changed.begin(), doc->updates->changed.end());
            doc->updates->changed.clear();
            const auto act = doc->watch.poll (doc->updates->edits.load (std::memory_order_relaxed), analysing, editor, mouse, now);
            if (act == ara::EditWatch::Act::none)
                continue;
            if (act == ara::EditWatch::Act::step)
                for (auto& [uid, c] : doc->channels)
                    if (changed.contains (reinterpret_cast<ARA::ARAAudioModificationHostRef> (c.get())))
                        c->userEdited = true;
            changed.clear();
            auto archive = storeArchive (*doc);
            if (archive.empty() || archive == doc->lastArchive)
                continue;
            doc->lastArchive = archive;
            if (doc->baseline.empty())
                doc->baseline = archive;
            const auto undoable = act == ara::EditWatch::Act::step;
            ++(undoable ? content.steps : content.refreshes);
            (*documentHook) ({ id, archive, doc->archiveId }, undoable);
        }
    }

    std::vector<AraHost::Progress> progressNow() const
    {
        std::vector<AraHost::Progress> out;
        for (const auto& [id, doc] : docs)
            for (const auto& [uid, c] : doc->channels)
                if (c->data != nullptr && c->data->analysing.load (std::memory_order_relaxed) != 0)
                    out.push_back ({ uid, doc->description.name, lynx::utf8text::toJuce (c->name), c->data->progress.load (std::memory_order_relaxed) });
        return out;
    }
    void reportProgress()
    {
        if (progressHook == nullptr || ! *progressHook)
            return;
        const auto now = progressNow();
        if (now.empty() && ! reportedBusy)
            return;
        reportedBusy = ! now.empty();
        (*progressHook) (now);
    }

    // What the plugin has of channel `c`'s audio: `level` 0 = playback region `region` (timeline seconds), 1 = the audio
    // modification (the edited audio, source seconds), 2 = the audio source (the plugin's analysis of the file)
    ara::ReadBack readContent (Doc& doc, Chan& c, int level, HM::PlaybackRegion* region)
    {
        ara::ReadBack out;
        auto& dc = doc.controller->get();
        if (c.source == nullptr || c.modification == nullptr || (level == 0 && region == nullptr))
            return out;
        const auto available = [&] (ARA::ARAContentType t) {
            return level == 0 ? dc.isPlaybackRegionContentAvailable (region->getPluginRef(), t)
                 : level == 1 ? dc.isAudioModificationContentAvailable (c.modification->getPluginRef(), t)
                              : dc.isAudioSourceContentAvailable (c.source->getPluginRef(), t);
        };
        const auto reader = [&] (ARA::ARAContentType t) {
            return level == 0 ? dc.createPlaybackRegionContentReader (region->getPluginRef(), t, nullptr)
                 : level == 1 ? dc.createAudioModificationContentReader (c.modification->getPluginRef(), t, nullptr)
                              : dc.createAudioSourceContentReader (c.source->getPluginRef(), t, nullptr);
        };
        const auto each = [&] (ARA::ARAContentType t, auto&& visit) {
            if (! available (t))
                return false;
            auto r = reader (t);
            if (r == nullptr)
                return false;
            const auto n = dc.getContentReaderEventCount (r);
            for (ARA::ARAInt32 i = 0; i < n; ++i)
                if (const auto* e = dc.getContentReaderDataForEvent (r, i))
                    visit (e);
            dc.destroyContentReader (r);
            return true;
        };
        out.notesAvailable = each (ARA::kARAContentTypeNotes, [&] (const void* e) {
            const auto& n = *static_cast<const ARA::ARAContentNote*> (e);
            out.notes.push_back ({ n.startPosition, n.noteDuration, n.pitchNumber, n.volume });
        });
        each (ARA::kARAContentTypeTempoEntries, [&] (const void* e) {
            const auto& t = *static_cast<const ARA::ARAContentTempoEntry*> (e);
            out.tempos.push_back ({ t.timePosition, t.quarterPosition });
        });
        each (ARA::kARAContentTypeKeySignatures, [&] (const void* e) {
            const auto& k = *static_cast<const ARA::ARAContentKeySignature*> (e);
            ara::KeySig s;
            s.root = k.root;
            std::copy (std::begin (k.intervals), std::end (k.intervals), s.intervals.begin());
            s.name = k.name != nullptr ? k.name : "";
            s.quarters = k.position;
            out.keys.push_back (s);
        });
        each (ARA::kARAContentTypeSheetChords, [&] (const void* e) {
            const auto& k = *static_cast<const ARA::ARAContentChord*> (e);
            ara::SheetChord s;
            s.root = k.root;
            s.bass = k.bass;
            std::copy (std::begin (k.intervals), std::end (k.intervals), s.intervals.begin());
            s.name = k.name != nullptr ? k.name : "";
            s.quarters = k.position;
            out.chords.push_back (s);
        });
        std::stable_sort (out.notes.begin(), out.notes.end(), [] (const ara::ReadNote& a, const ara::ReadNote& b) { return a.start < b.start; });
        out.from = level == 0 ? "region" : level == 1 ? "modification" : "source";
        return out;
    }

    std::pair<Doc*, Chan*> find (std::uint64_t channelUid)
    {
        for (auto& [id, doc] : docs)
            if (auto it = doc->channels.find (channelUid); it != doc->channels.end() && it->second->source != nullptr)
                return { doc.get(), it->second.get() };
        return { nullptr, nullptr };
    }

    // the channel's model objects (in an edit); false: its sample is not there
    bool makeChannel (Doc& doc, Chan& c, const ChanPlan& def, int order)
    {
        auto& dc = doc.controller->get();
        c.uid = def.uid;
        c.path = def.path;
        c.name = def.name;
        c.order = order;
        c.stretchOk = (doc.transformations & ARA::kARAPlaybackTransformationTimestretch) != 0;
        auto sample = samples ? samples (def.path) : nullptr;
        if (sample == nullptr || sample->frames() == 0)
            return false;
        c.data = std::make_unique<SourceData>();
        c.data->sample = sample;
        const auto sourceId = ara::sourceId (def.uid), modId = ara::modificationId (def.uid);
        auto sp = HM::AudioSource::getEmptyProperties();
        sp.name = def.name.c_str();
        sp.persistentID = sourceId.c_str();
        sp.sampleCount = (ARA::ARASampleCount) sample->frames();
        sp.sampleRate = sample->sampleRate;
        sp.channelCount = sample->isStereo() ? 2 : 1;
        sp.merits64BitSamples = false;
        c.source = std::make_unique<HM::AudioSource> (reinterpret_cast<ARA::ARAAudioSourceHostRef> (c.data.get()), dc, sp);
        c.source->enableAudioSourceSamplesAccess (true);
        auto mp = HM::AudioModification::getEmptyProperties();
        mp.name = def.name.c_str();
        mp.persistentID = modId.c_str();
        c.modification = std::make_unique<HM::AudioModification> (reinterpret_cast<ARA::ARAAudioModificationHostRef> (&c), dc, *c.source, mp);
        auto qp = HM::RegionSequence::getEmptyProperties();
        qp.name = def.name.c_str();
        qp.orderIndex = order;
        qp.musicalContextRef = doc.context->getPluginRef();
        qp.color = nullptr;
        c.sequence = std::make_unique<HM::RegionSequence> (reinterpret_cast<ARA::ARARegionSequenceHostRef> (&c), dc, qp);
        return true;
    }

    // the channel's regions as `wanted`; returns whether the set of regions changed (then the renderers must follow)
    bool placeRegions (Doc& doc, Chan& c, const std::vector<ara::Region>& wanted, std::vector<HM::PlaybackRegion*>& added,
                       std::vector<std::uint64_t>& removed)
    {
        auto& dc = doc.controller->get();
        std::set<std::uint64_t> keep;
        for (const auto& r : wanted)
        {
            keep.insert (r.clipUid);
            const auto props = regionProps (r, doc, c, c.name.c_str());
            if (auto it = c.regions.find (r.clipUid); it != c.regions.end())
            {
                if (! ara::samePlace (c.placed[r.clipUid], r)) // (round 190xk: not its Playlist index, gap S7)
                {
                    it->second->update (props);
                    ++stats.regionsChanged;
                }
            }
            else
            {
                c.regions[r.clipUid] = std::make_unique<HM::PlaybackRegion> (reinterpret_cast<ARA::ARAPlaybackRegionHostRef> (&c.placed[r.clipUid]), dc, *c.modification, props);
                added.push_back (c.regions[r.clipUid].get());
                ++stats.regionsMade;
            }
            c.placed[r.clipUid] = r;
        }
        for (const auto& [uid, region] : c.regions)
            if (! keep.contains (uid))
                removed.push_back (uid);
        return ! added.empty() || ! removed.empty();
    }

    std::shared_ptr<Binding> bind (Doc& doc, Chan& c, std::unique_ptr<juce::AudioPluginInstance> instance)
    {
        auto b = std::make_shared<Binding>();
        b->controller = doc.controller;
        b->name = doc.description.name.toStdString();
        b->sampleRate = sampleRate;
        const auto roles = ARA::kARAPlaybackRendererRole | ARA::kARAEditorRendererRole | ARA::kARAEditorViewRole;
        auto extension = doc.controller->dc->bindDocumentToPluginInstance (*instance, roles, roles);
        if (! extension.isValid())
        {
            error = doc.description.name + ": it refused the ARA document";
            return nullptr;
        }
        b->raw = rawOf (extension);
        b->playback = extension.getPlaybackRendererInterface();
        b->editor = extension.getEditorRendererInterface();
        b->plugin = std::move (instance);
        b->map = doc.map;
        b->levels = c.levels;
        b->plugin->setPlayHead (&b->playHead); // (round 190oq: the tempo map's seconds)
        for (auto& [uid, region] : c.regions)
        {
            b->playback.add (*region);
            b->editor.add (*region);
        }
        preparePlugin (*b->plugin, sampleRate, PluginHost::maxBlockSize);
        b->ready = true;
        return b;
    }

    std::vector<AraDocumentArchive> archives()
    {
        std::vector<AraDocumentArchive> out;
        for (auto& [id, doc] : docs)
            if (auto a = storeArchive (*doc); ! a.empty())
            {
                // (round 190yd: the song gets this one, so the document holds what the song says)
                if (keepsArchives())
                    doc->lastArchive = a;
                out.push_back ({ id, std::move (a), doc->archiveId });
            }
        return out;
    }

    // ---- round 190xk (gap S7): the plan, the comparison, the held changes -------------------------------------------
    // round 190wp (port, 190yj): every sync hands each channel its clips' gain and fades, with the document's map, and
    // swaps them into its binding under the plugin's callback lock (a gain or fade edit moves no region, so the plan's
    // compare says "none" for it)
    void updateLevels (const Plan& plan)
    {
        for (const auto& d : plan.docs)
            if (auto it = docs.find (d.pluginId); it != docs.end())
                for (const auto& p : d.channels)
                    if (auto c = it->second->channels.find (p.uid); c != it->second->channels.end() && p.levels != nullptr)
                    {
                        auto levels = std::make_shared<ara::ClipLevels> (*p.levels);
                        levels->map = it->second->map;
                        c->second->levels = std::move (levels);
                        if (c->second->binding != nullptr && c->second->binding->plugin != nullptr)
                        {
                            const juce::ScopedLock hold (c->second->binding->plugin->getCallbackLock());
                            c->second->binding->levels = c->second->levels;
                        }
                    }
    }

    Plan makePlan (const Song& song) const
    {
        Plan plan;
        plan.map = ara::timeMap (song);
        plan.tempos = ara::tempoEntries (plan.map);
        plan.bars = ara::barSignatures (song);
        plan.keys = ara::keySignatures (song);  // (round 190yd)
        plan.chords = ara::sheetChords (song);
        for (const auto& a : song.araDocuments)
            plan.archives[a.pluginId] = a;
        std::map<std::string, std::size_t> at;
        for (int i = 0; i < (int) song.channels.size(); ++i)
        {
            const auto& c = song.channels[(std::size_t) i];
            if (! ara::isAraChannel (song, i) || failed.contains (c.ara.pluginId))
                continue;
            auto [it, made] = at.try_emplace (c.ara.pluginId, plan.docs.size());
            if (made)
                plan.docs.push_back ({ c.ara.pluginId, lynx::utf8text::toJuce (c.ara.pluginName), {} });
            auto regions = ara::regionsOf (song, i, 0.0, &plan.map);
            auto levels = std::make_shared<const ara::ClipLevels> (ara::clipLevelsOf (song, regions));
            plan.docs[it->second].channels.push_back ({ c.uid, c.samplePath, c.name, std::move (regions), std::move (levels) });
        }
        std::sort (plan.docs.begin(), plan.docs.end(), [] (const DocPlan& x, const DocPlan& y) { return x.pluginId < y.pluginId; });
        return plan;
    }

    static double sampleSeconds (const Chan& c)
    {
        const auto& s = *c.data->sample;
        return s.sampleRate > 0.0 ? (double) s.frames() / s.sampleRate : 0.0;
    }
    static std::vector<ara::Region> regionsFor (const Chan& c, const ChanPlan& p)
    {
        auto r = p.regions;
        ara::clipToSource (r, sampleSeconds (c));
        return r;
    }

    // whether the plugin has channel `c`'s regions as `wanted`
    static bool sameRegions (const Chan& c, const std::vector<ara::Region>& wanted)
    {
        if (wanted.size() != c.regions.size())
            return false;
        for (const auto& r : wanted)
        {
            const auto it = c.placed.find (r.clipUid);
            if (! c.regions.contains (r.clipUid) || it == c.placed.end() || ! ara::samePlace (it->second, r))
                return false;
        }
        return true;
    }

    // what a plan changes: nothing; only regions or the timeline (may wait during a gesture); documents, channels or
    // instances (now)
    enum class Change
    {
        none,
        regions,
        structure
    };
    Change compare (const Plan& plan)
    {
        auto change = Change::none;
        std::size_t known = 0;
        for (const auto& d : plan.docs)
        {
            const auto it = docs.find (d.pluginId);
            if (it == docs.end())
                return Change::structure;
            ++known;
            auto& doc = *it->second;
            if (d.channels.size() != doc.channels.size())
                return Change::structure;
            for (const auto& p : d.channels)
            {
                const auto c = doc.channels.find (p.uid);
                if (c == doc.channels.end() || c->second->path != p.path || c->second->binding == nullptr || c->second->data == nullptr)
                    return Change::structure;
                if (change == Change::none && ! sameRegions (*c->second, regionsFor (*c->second, p)))
                    change = Change::regions;
            }
            if (change == Change::none && ! sameTimeline (doc, plan))
                change = Change::regions;
            std::string archive, archiveId;
            if (restoreDue (doc, plan, archive, archiveId)) // (round 190yd: an undo / redo of an edit made in the plugin)
                return Change::structure;
        }
        return known != docs.size() ? Change::structure : change;
    }

    // whether a mouse gesture is going on
    static bool gesture (const std::function<bool()>& hook)
    {
        if (hook)
            return hook();
        return juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown();
    }
    // whether region changes may go to the plugins now
    bool dueNow (bool inGesture) const
    {
        return juce::Time::getMillisecondCounterHiRes() - lastApplyEnd >= ara::regionUpdateGapMs (lastApplyMs, inGesture);
    }

    // a plan held back: sent by the timer when it is due (the gesture over: at once), or by flush
    std::unique_ptr<Plan> held;
    bool heldInGesture = false;
    struct Later final : juce::Timer
    {
        std::function<void()> due;
        void timerCallback() override
        {
            if (due)
                due();
        }
    };
    Later later;
    std::function<bool()>* gestureHook = nullptr;

    void dropHeld()
    {
        held.reset();
        heldInGesture = false;
        later.stopTimer();
    }

    void hold (Plan plan, bool inGesture, std::function<void()> send)
    {
        held = std::make_unique<Plan> (std::move (plan));
        heldInGesture = heldInGesture || inGesture;
        ++stats.heldBack;
        later.due = [this, send = std::move (send)] {
            if (held == nullptr)
            {
                later.stopTimer();
                return;
            }
            const auto now = gesture (*gestureHook);
            if (now ? dueNow (true) : (heldInGesture || dueNow (false)))
                send();
        };
        if (! later.isTimerRunning())
            later.startTimer (30);
    }

    double lastApplyEnd = -1.0e12, lastApplyMs = 0.0; // (the last change sent: when it ended, how long it took)

    // ---- sends a plan to the plugins: documents, channels, regions, timeline (round 190kx's sync, from a plan) --------
    void apply (const Plan& plan, juce::String& hostError);
    std::vector<Doc*> touched; // (round 190yd: the documents apply edited)
};

AraHost::AraHost (PluginHost& plugins, SampleProvider samples) : impl (std::make_unique<Impl> (plugins, std::move (samples)))
{
    impl->playbackHook = &onPlaybackRequest;
    impl->gestureHook = &gestureActive;
    impl->documentHook = &onDocumentChanged; // (round 190yd)
    impl->progressHook = &onAnalysisProgress;
}

AraHost::~AraHost() { reset(); }

bool AraHost::available() noexcept { return true; }

bool AraHost::isAraInstrument (const Instrument* instrument) noexcept { return dynamic_cast<const AraInstrument*> (instrument) != nullptr; }

void AraHost::reset()
{
    impl->dropHeld();
    impl->docs.clear();
    impl->failed.clear();
    impl->pendingArchives.clear();
}

void AraHost::sync (const Song& song, double sampleRate)
{
    JUCE_ASSERT_MESSAGE_THREAD
    ++impl->stats.syncs;
    if (sampleRate > 0.0)
        impl->sampleRate = sampleRate;
    // the archives of documents not made yet (a project just opened); a made document keeps its own state
    for (const auto& a : song.araDocuments)
        if (! impl->docs.contains (a.pluginId))
        {
            auto it = std::find_if (impl->pendingArchives.begin(), impl->pendingArchives.end(), [&a] (const auto& p) { return p.pluginId == a.pluginId; });
            if (it == impl->pendingArchives.end())
                impl->pendingArchives.push_back (a);
            else
                *it = a;
        }

    // round 190xk (gap S7): what the documents should hold, then only what changed goes to the plugins. Before, every
    // edit of the song (a clip drag: one per mouse move) opened an edit in every document and told the plugin about each
    // region whose Playlist index had moved; Melodyne stalled the UI thread for seconds (hang reports, 0.1.34)
    auto plan = impl->makePlan (song);
    impl->updateLevels (plan); // (round 190wp)
    switch (impl->compare (plan))
    {
        case Impl::Change::none:
            ++impl->stats.unchanged;
            impl->dropHeld(); // (an edit undone before it went: nothing to send)
            break;
        case Impl::Change::regions:
            // region moves: sent now, or held while a gesture goes on (and while a slow plugin's last update is recent)
            if (impl->held != nullptr || ! impl->dueNow (impl->gesture (gestureActive)))
            {
                impl->hold (std::move (plan), impl->gesture (gestureActive), [this] { flush(); });
                break;
            }
            impl->apply (plan, error);
            break;
        case Impl::Change::structure:
            impl->dropHeld();
            impl->apply (plan, error);
            break;
    }
}

void AraHost::flush()
{
    JUCE_ASSERT_MESSAGE_THREAD
    if (impl->held == nullptr)
        return;
    auto plan = std::move (impl->held);
    impl->dropHeld();
    ++impl->stats.appliedLater;
    // (a document or channel may have gone meanwhile, a plugin failed: the plan is compared again; nothing changed:
    // nothing is sent)
    if (impl->compare (*plan) != Impl::Change::none)
        impl->apply (*plan, error);
}

void AraHost::Impl::apply (const Plan& plan, juce::String& hostError)
{
    const auto applyStart = juce::Time::getMillisecondCounterHiRes();
    touched.clear();
    bool made = false; // (a document, channel or instance made: its cost says nothing about the next region change)
    for (auto& [id, doc] : docs)
        for (auto& [uid, c] : doc->channels)
            c->seen = false;

    for (const auto& d : plan.docs)
    {
        const auto& pluginId = d.pluginId;
        if (failed.contains (pluginId)) // (it failed in this pass: the plan was made before)
            continue;
        // a document whose channels, regions and timeline are what the plan says: nothing to tell its plugin (round
        // 190xk: no empty edit cycle per document and song edit)
        std::string undoArchive, undoArchiveId; // (round 190yd: an undo / redo of an edit made in the plugin)
        if (auto it = docs.find (pluginId); it != docs.end())
            restoreDue (*it->second, plan, undoArchive, undoArchiveId);
        if (auto it = docs.find (pluginId); it != docs.end() && undoArchive.empty() && d.channels.size() == it->second->channels.size() && sameTimeline (*it->second, plan)
            && std::all_of (d.channels.begin(), d.channels.end(), [&it] (const ChanPlan& p) {
                   const auto c = it->second->channels.find (p.uid);
                   return c != it->second->channels.end() && c->second->path == p.path && c->second->binding != nullptr
                          && sameRegions (*c->second, regionsFor (*c->second, p));
               }))
        {
            for (auto& [uid, c] : it->second->channels)
                c->seen = true;
            continue;
        }
        auto description = plugins.find (lynx::utf8text::toJuce (pluginId));
        if (description == nullptr)
        {
            // (not failed for good: the plugin list may still be loading, or a scan may add it; asked again next time)
            hostError = d.pluginName + ": not installed";
            logLine (hostError);
            continue;
        }
        Doc* doc = nullptr;
        std::unique_ptr<juce::AudioPluginInstance> first;
        bool fresh = false; // (the document is made in this sync: the song's archive of it is given back)
        if (auto it = docs.find (pluginId); it != docs.end())
            doc = it->second.get();
        else
        {
            fresh = made = true;
            juce::String why;
            first = createInstance (*description, why);
            if (first == nullptr || (doc = docFor (pluginId, *description, first)) == nullptr)
            {
                hostError = error.isNotEmpty() ? error : description->name + ": " + why;
                logLine (hostError);
                failed.insert (pluginId);
                continue;
            }
        }
        setTimeline (*doc, plan);
        touched.push_back (doc);

        // round 190yd (B12, shared undo): the song's archive of the document moved (an undo or redo across an edit made in
        // the plugin's window): the plugin gets it back into the document it has (ARA 2: restoring into existing objects)
        if (! fresh && ! undoArchive.empty())
        {
            if (restoreInto (*doc, undoArchive, undoArchiveId, nullptr, false))
            {
                ++content.restores;
                for (auto& [uid, c] : doc->channels)
                    c->restored = true;
            }
            else
            {
                ++content.restoreFailures;
                hostError = description->name + ": its edits could not be given back (undo)";
                logLine (hostError);
            }
            doc->lastArchive = undoArchive; // (not asked again for the same one)
        }

        // the model: channels and their regions, in one edit (with the archive given back in it for a fresh document)
        struct Pending
        {
            Chan* chan;
            std::vector<HM::PlaybackRegion*> added;
            std::vector<std::uint64_t> removed;
        };
        std::vector<Pending> changes;
        std::vector<Chan*> unbound;
        {
            const juce::ARAEditGuard guard (doc->controller->get());
            ++stats.editCycles;
            int order = 0;
            for (const auto& def : d.channels)
            {
                auto& slot = doc->channels[def.uid];
                if (slot != nullptr && slot->path != def.path)
                {
                    // another sample: the channel starts over (its edits were for the old audio)
                    stats.reprepared += slot->binding != nullptr ? 1 : 0;
                    if (slot->binding != nullptr)
                        slot->binding->unprepared ([&slot] { slot->regions.clear(); });
                    slot.reset();
                }
                if (slot == nullptr)
                {
                    made = true;
                    slot = std::make_unique<Chan>();
                    if (! makeChannel (*doc, *slot, def, order))
                    {
                        logLine ("channel " + lynx::utf8text::toJuce (def.name) + ": its sample is not loaded (" + lynx::utf8text::toJuce (def.path) + ")");
                        doc->channels.erase (def.uid);
                        continue;
                    }
                    // round 190yd (B12): a channel made again in a document that exists (its "Stop editing" undone):
                    // its edits from the song's archive of the document, that channel's objects only
                    if (! fresh && keepsArchives())
                        if (auto a = plan.archives.find (pluginId); a != plan.archives.end() && ! a->second.archive.empty())
                        {
                            const auto src = ara::sourceId (def.uid), mod = ara::modificationId (def.uid);
                            const char* srcIds[] = { src.c_str() };
                            const char* modIds[] = { mod.c_str() };
                            ARA::ARARestoreObjectsFilter filter {};
                            filter.structSize = ARA::kARARestoreObjectsFilterMinSize;
                            filter.documentData = false;
                            filter.audioSourceIDsCount = 1;
                            filter.audioSourceArchiveIDs = srcIds;
                            filter.audioSourceCurrentIDs = srcIds;
                            filter.audioModificationIDsCount = 1;
                            filter.audioModificationArchiveIDs = modIds;
                            filter.audioModificationCurrentIDs = modIds;
                            if (restoreInto (*doc, a->second.archive, a->second.archiveId, &filter, true))
                            {
                                slot->restored = true;
                                ++content.restores;
                            }
                        }
                }
                auto& c = *slot;
                c.seen = true;
                Pending p { &c, {}, {} };
                if (placeRegions (*doc, c, regionsFor (c, def), p.added, p.removed))
                    changes.push_back (std::move (p));
                if (def.levels != nullptr && c.levels == nullptr) // (round 190wp: a new channel's levels before it binds)
                {
                    auto levels = std::make_shared<ara::ClipLevels> (*def.levels);
                    levels->map = doc->map;
                    c.levels = std::move (levels);
                }
                // GAP-ARA-07 (round 190wp): no instance for a channel with nothing to play (its only clip muted: the
                // render of such a project never finished, the plugin bound with no region); its document keeps the edits
                if (c.binding == nullptr && ! def.regions.empty())
                    unbound.push_back (&c);
                ++order;
            }
            if (fresh)
                for (auto it = pendingArchives.begin(); it != pendingArchives.end(); ++it)
                    if (it->pluginId == pluginId)
                    {
                        juce::MemoryOutputStream decoded;
                        if (juce::Base64::convertFromBase64 (decoded, lynx::utf8text::toJuce (it->archive)))
                        {
                            ArchiveIn block;
                            block.data = juce::MemoryBlock (decoded.getData(), decoded.getDataSize());
                            // (an archive saved without its id: the plugin's own, the only one it can be from)
                            block.archiveId = ! it->archiveId.empty() ? it->archiveId : doc->archiveId;
                            if (! doc->controller->get().restoreObjectsFromArchive (reinterpret_cast<ARA::ARAArchiveReaderHostRef> (&block), nullptr))
                                hostError = description->name + ": its saved edits could not be read";
                            else
                                for (auto& [uid, c] : doc->channels)
                                    c->restored = true; // (round 190yd: "Stop editing" compares their notes first)
                            doc->lastArchive = it->archive; // (round 190yd: what the song says it holds)
                        }
                        pendingArchives.erase (it);
                        break;
                    }
        }

        // the renderers follow the region sets (each bound instance unprepared around its own change)
        for (auto& p : changes)
        {
            auto& c = *p.chan;
            const auto apply = [&] {
                for (auto* r : p.added)
                    if (c.binding != nullptr)
                    {
                        c.binding->playback.add (*r);
                        c.binding->editor.add (*r);
                    }
                {
                    const juce::ARAEditGuard guard (doc->controller->get());
                    ++stats.editCycles;
                    stats.regionsRemoved += p.removed.size();
                    for (const auto uid : p.removed)
                    {
                        c.regions.erase (uid); // (its registries take it out of the renderers as it goes)
                        c.placed.erase (uid);
                    }
                }
            };
            if (c.binding != nullptr)
            {
                ++stats.reprepared;
                c.binding->unprepared (apply);
            }
            else
                apply();
        }

        // an instance for each channel that has none yet (the first one made for the document is used first)
        for (auto* c : unbound)
        {
            auto instance = std::move (first);
            if (instance == nullptr)
            {
                juce::String why;
                instance = createInstance (*description, why);
                if (instance == nullptr)
                {
                    hostError = description->name + ": " + why;
                    continue;
                }
            }
            made = true;
            c->binding = bind (*doc, *c, std::move (instance));
            logLine (description->name + " bound to channel " + lynx::utf8text::toJuce (c->name) + (c->binding != nullptr ? ": ok" : ": " + error)
                     + " (" + juce::String ((int) c->regions.size()) + " region(s))");
        }
    }

    // channels that are no longer ARA channels (or gone), then documents without channels
    for (auto it = docs.begin(); it != docs.end();)
    {
        auto& doc = *it->second;
        for (auto c = doc.channels.begin(); c != doc.channels.end();)
        {
            if (c->second->seen)
            {
                ++c;
                continue;
            }
            {
                const juce::ARAEditGuard guard (doc.controller->get());
                ++stats.editCycles;
                auto& chan = *c->second;
                stats.reprepared += chan.binding != nullptr ? 1 : 0;
                if (chan.binding != nullptr)
                    chan.binding->unprepared ([&chan] { chan.regions.clear(); });
                chan.regions.clear();
                chan.sequence.reset();
                chan.modification.reset();
                chan.source.reset();
            }
            c = doc.channels.erase (c);
        }
        if (doc.channels.empty())
            it = docs.erase (it);
        else
            ++it;
    }
    // round 190yd (B12): what the plugins report after the host's own edits is not the user's (shared undo)
    for (auto* doc : touched)
        if (std::any_of (docs.begin(), docs.end(), [doc] (const auto& d) { return d.second.get() == doc; }))
            absorb (*doc);
    touched.clear();
    heartbeat();
    lastApplyEnd = juce::Time::getMillisecondCounterHiRes();
    const auto took = lastApplyEnd - applyStart;
    if (! made) // (the cost of telling the plugin about changes, which paces the next ones)
        lastApplyMs = took;
    stats.modelMs += took;
    stats.longestMs = std::max (stats.longestMs, took);
}


// ---- round 190yd (ledger B12) -------------------------------------------------------------------------------------------
ara::ReadBack AraHost::readBack (std::uint64_t channelUid, std::uint64_t clipUid)
{
    JUCE_ASSERT_MESSAGE_THREAD
    flush();
    auto [doc, c] = impl->find (channelUid);
    if (doc == nullptr)
        return {};
    const auto region = c->regions.find (clipUid);
    const auto placed = c->placed.find (clipUid);
    if (region == c->regions.end() || placed == c->placed.end())
        return {};
    auto out = impl->readContent (*doc, *c, 0, region->second.get());
    // (a plugin that describes the audio and not the regions: the edited audio's notes, where the clip plays them)
    for (const auto level : { 1, 2 })
    {
        if (out.notesAvailable && ! out.tempos.empty() && ! out.keys.empty())
            break;
        auto more = impl->readContent (*doc, *c, level, nullptr);
        if (! out.notesAvailable && more.notesAvailable)
        {
            out.notesAvailable = true;
            out.from = more.from;
            for (auto n : more.notes)
                if (ara::toTimeline (placed->second, n))
                    out.notes.push_back (n);
        }
        if (out.tempos.empty())
            out.tempos = more.tempos;
        if (out.keys.empty())
            out.keys = more.keys;
        if (out.chords.empty())
            out.chords = more.chords;
    }
    return out;
}

ara::ReadBack AraHost::readBackChannel (std::uint64_t channelUid, bool unedited)
{
    JUCE_ASSERT_MESSAGE_THREAD
    auto [doc, c] = impl->find (channelUid);
    return doc == nullptr ? ara::ReadBack {} : impl->readContent (*doc, *c, unedited ? 2 : 1, nullptr);
}

bool AraHost::hasEdits (std::uint64_t channelUid)
{
    JUCE_ASSERT_MESSAGE_THREAD
    auto [doc, c] = impl->find (channelUid);
    if (doc == nullptr)
        return false;
    if (c->userEdited)
        return true;
    if (! c->restored)
        return false;
    // (edits from a saved document: what the plugin hears differs from what it analysed. Not comparable: ask anyway)
    const auto edited = impl->readContent (*doc, *c, 1, nullptr), source = impl->readContent (*doc, *c, 2, nullptr);
    return ! edited.notesAvailable || ! source.notesAvailable || ara::notesDiffer (edited.notes, source.notes);
}

std::vector<AraHost::Progress> AraHost::analysisProgress() const { return impl->progressNow(); }

AraHost::ContentStats AraHost::contentStats() const
{
    auto out = impl->content;
    for (const auto& [id, doc] : impl->docs)
    {
        out.keyReads += doc->timeline->keyReads.load();
        out.chordReads += doc->timeline->chordReads.load();
        out.tempoReads += doc->timeline->tempoReads.load();
        out.barReads += doc->timeline->barReads.load();
    }
    return out;
}

AraHost::Stats AraHost::stats() const { return impl->stats; }

std::vector<AraHost::PlacedRegion> AraHost::placedRegions (std::uint64_t channelUid) const
{
    std::vector<PlacedRegion> out;
    for (const auto& [id, doc] : impl->docs)
        if (auto it = doc->channels.find (channelUid); it != doc->channels.end())
            for (const auto& [uid, r] : it->second->placed)
                if (it->second->regions.contains (uid))
                    out.push_back ({ uid, r.playStart, r.playDuration, r.sourceStart, r.sourceDuration });
    return out;
}

std::shared_ptr<Instrument> AraHost::instrumentFor (const ChannelDef& channel, double sampleRate)
{
    for (auto& [id, doc] : impl->docs)
        if (id == channel.ara.pluginId)
            if (auto it = doc->channels.find (channel.uid); it != doc->channels.end() && it->second->binding != nullptr)
            {
                auto b = it->second->binding;
                if (sampleRate > 0.0 && b->sampleRate != sampleRate)
                {
                    b->sampleRate = sampleRate;
                    b->unprepared ([] {});
                }
                auto& chan = *it->second;
                if (chan.instrument == nullptr || static_cast<AraInstrument*> (chan.instrument.get())->binding != b)
                    chan.instrument = std::make_shared<AraInstrument> (b);
                return chan.instrument;
            }
    return nullptr;
}

juce::AudioPluginInstance* AraHost::pluginOf (std::uint64_t channelUid)
{
    for (auto& [id, doc] : impl->docs)
        if (auto it = doc->channels.find (channelUid); it != doc->channels.end() && it->second->binding != nullptr)
            return it->second->binding->plugin.get();
    return nullptr;
}

std::shared_ptr<void> AraHost::ownerOf (std::uint64_t channelUid)
{
    for (auto& [id, doc] : impl->docs)
        if (auto it = doc->channels.find (channelUid); it != doc->channels.end() && it->second->binding != nullptr)
            return it->second->binding;
    return nullptr;
}

void AraHost::showInEditor (std::uint64_t channelUid, const std::vector<std::uint64_t>& clipUids)
{
    flush(); // (round 190xk: the editor shows the regions as the song has them)
    for (auto& [id, doc] : impl->docs)
        if (auto it = doc->channels.find (channelUid); it != doc->channels.end() && it->second->binding != nullptr)
        {
            auto& c = *it->second;
            const auto* raw = c.binding->raw;
            if (raw == nullptr || raw->editorViewInterface == nullptr || raw->editorViewRef == nullptr)
                return;
            std::vector<ARA::ARAPlaybackRegionRef> refs;
            for (const auto& [uid, region] : c.regions)
                if (clipUids.empty() || std::find (clipUids.begin(), clipUids.end(), uid) != clipUids.end())
                    refs.push_back (region->getPluginRef());
            const ARA::ARARegionSequenceRef sequence = c.sequence->getPluginRef();
            ARA::ARAViewSelection selection {};
            selection.structSize = ARA::kARAViewSelectionMinSize;
            selection.playbackRegionRefsCount = refs.size();
            selection.playbackRegionRefs = refs.data();
            selection.regionSequenceRefsCount = 1;
            selection.regionSequenceRefs = &sequence;
            selection.timeRange = nullptr;
            raw->editorViewInterface->notifySelection (raw->editorViewRef, &selection);
            return;
        }
}

void AraHost::showChannelsInEditor (std::uint64_t editorChannel, const std::vector<std::uint64_t>& channelUids)
{
    flush();
    for (auto& [id, doc] : impl->docs)
        if (auto it = doc->channels.find (editorChannel); it != doc->channels.end() && it->second->binding != nullptr)
        {
            const auto* raw = it->second->binding->raw;
            if (raw == nullptr || raw->editorViewInterface == nullptr || raw->editorViewRef == nullptr)
                return;
            std::vector<ARA::ARAPlaybackRegionRef> refs;
            std::vector<ARA::ARARegionSequenceRef> sequences;
            for (const auto uid : channelUids)
                if (auto c = doc->channels.find (uid); c != doc->channels.end() && c->second->sequence != nullptr)
                {
                    sequences.push_back (c->second->sequence->getPluginRef());
                    for (const auto& [clip, region] : c->second->regions)
                        refs.push_back (region->getPluginRef());
                }
            ARA::ARAViewSelection selection {};
            selection.structSize = ARA::kARAViewSelectionMinSize;
            selection.playbackRegionRefsCount = refs.size();
            selection.playbackRegionRefs = refs.data();
            selection.regionSequenceRefsCount = sequences.size();
            selection.regionSequenceRefs = sequences.data();
            selection.timeRange = nullptr;
            raw->editorViewInterface->notifySelection (raw->editorViewRef, &selection);
            return;
        }
}

std::vector<AraDocumentArchive> AraHost::archives()
{
    flush(); // (round 190xk: region moves held during a gesture are in the document a save writes)
    auto out = impl->archives();
    for (const auto& p : impl->pendingArchives) // (a document not made again keeps what the project had)
        if (std::none_of (out.begin(), out.end(), [&p] (const auto& a) { return a.pluginId == p.pluginId; }))
            out.push_back (p);
    return out;
}

bool AraHost::analysing()
{
    // (on the message thread it asks the plugins now; elsewhere it reads what the heartbeat last found)
    if (juce::MessageManager::existsAndIsCurrentThread())
    {
        flush(); // (round 190xk: an export renders the regions as the song has them)
        return impl->busy = impl->poll();
    }
    return impl->busy.load();
}

int AraHost::documentCount() const { return (int) impl->docs.size(); }

int AraHost::instanceCount() const
{
    int n = 0;
    for (auto& [id, doc] : impl->docs)
        for (auto& [uid, c] : doc->channels)
            n += c->binding != nullptr ? 1 : 0;
    return n;
}
#endif
} // namespace lynx
