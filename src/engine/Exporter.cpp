#include "engine/Exporter.h"
#include <atomic> // (round 193d)
#include "engine/SafeText.h"
#include "core/ExportNaming.h"
#include "engine/SafeWrite.h"
#include "core/AraRegions.h"
#include "engine/AraHost.h"
#include "core/MixerOps.h" // (round 190my: the Current track)

#include "core/Mastering.h"

#include "core/Dither.h"
#include "core/MessageThreadOwned.h"
#include "core/Mp3Encoder.h"
#include "engine/AacEncoder.h"
#include "engine/AudioEngine.h"
#include "core/Patcher.h"
#include "core/Surround.h"
#include "engine/PluginHost.h"
#include "engine/PluginSandbox.h"
#include "engine/PowerHints.h"
#include "engine/SessionPack.h"
#include "engine/Text.h"
#include "platform/CrashGuard.h" // (round 192b: the list of unfinished exports)
#include "platform/Paths.h"
#include "ui/I18n.h"

namespace lynx
{
using namespace exportopts;

juce::String exportExtension (ExportSettings::Format format)
{
    switch (format)
    {
        case ExportSettings::Format::flac24: return ".flac";
        case ExportSettings::Format::ogg: return ".ogg";
        default: return ".wav";
    }
}

Options ExportSettings::toOptions() const
{
    Options o;
    switch (format)
    {
        case Format::wav16: o.format = exportopts::Format::wav; o.wavBits = 16; break;
        case Format::wav24: o.format = exportopts::Format::wav; o.wavBits = 24; break;
        case Format::wav32Float: o.format = exportopts::Format::wav; o.wavBits = 32; break;
        case Format::flac24: o.format = exportopts::Format::flac; o.flacBits = 24; o.flacLevel = 0; break;
        case Format::ogg: o.format = exportopts::Format::ogg; o.oggKbps = 256; break;
    }
    o.dither = format == Format::wav16 ? DitherMode::shaped : DitherMode::none; // as LYNX always did
    o.sampleRate = sampleRate;
    o.range = wholeSong ? Range::song : Range::pattern;
    o.tail = TailMode::leave;
    o.maxTailSeconds = tailSeconds;
    return o;
}

namespace
{
// The file of format `f` in an export whose first file is `main`: the same name with f's extension, and, issue #483
// (round 191m), the wildcards that depend on the format ($bitdepth, $format...) filled for f (Options::formatRenames,
// from the Export window)
// (`make`: the folder a wildcard names is made; the list of an export's files only asks)
juce::File fileOfFormat (const Options& o, const juce::File& main, exportopts::Format f, bool make = true)
{
    if (f == o.format)
        return main;
    const auto file = main.withFileExtension (extension (f));
    const auto index = (std::size_t) f;
    if (index >= o.formatRenames.size() || o.formatRenames[index].first.empty())
        return file;
    const auto sep = juce::File::getSeparatorString();
    const auto path = file.getFullPathName().replace (sep, "/").toStdString();
    const auto renamed = exportnaming::applyRename (path, { o.formatRenames[index].first, o.formatRenames[index].second });
    if (renamed == path)
        return file;
    const auto result = juce::File (lynx::utf8text::toJuce (renamed).replace ("/", sep));
    return ! make || result.getParentDirectory().exists() || result.getParentDirectory().createDirectory() ? result : file;
}

// M4A without a system AAC encoder (Linux; a Windows N edition without the Media Feature Pack): said before the render
bool formatsWritable (const Options& o, juce::String& error)
{
    for (const auto f : formatsOf (o))
        if (f == exportopts::Format::aac && ! aac::available())
        {
            error = lynx::utf8text::toJuce (aac::unavailableReason());
            return false;
        }
    return true;
}

// tail length in ticks for `seconds` at the tempo where the music ends
std::int64_t tailTicksFor (const Song& song, const Options& o, std::int64_t& musicTicks, std::int64_t& loopTicks)
{
    makeRenderSong (song, o, 0, musicTicks, loopTicks);
    const auto seconds = o.tail == TailMode::cut ? 0.0 : o.maxTailSeconds;
    return (std::int64_t) (seconds * song.tempoAt ((double) musicTicks) * ppq / 60.0);
}

double tailSecondsFor (const Options& o)
{
    return o.tail == TailMode::cut ? 0.0 : o.maxTailSeconds;
}

// Round 162 (issue #9: exporting over a file of the same name failed): the file is written next to the target under a
// temporary name and replaces it only once complete, so a cancelled or failed export leaves the old file as it was. A
// target another program holds open (a media player, a preview) is reported before the render starts.
bool canReplace (const juce::File& target)
{
    if (! target.exists())
        return true;
    if (target.isDirectory())
        return false;
    juce::FileOutputStream probe (target); // opening for writing fails while another program holds it (Windows)
    return probe.openedOk();
}

juce::String inUseMessage (const juce::File& target)
{
    return tr ("\"{0}\" is in use by another program (a media player, or a preview). Close it, or export with another name.",
               { target.getFileName() });
}

bool replaceTarget (juce::TemporaryFile& temp, const juce::File& target, juce::String& error)
{
    if (temp.overwriteTargetFileWithTemporary())
        return true;
    error = canReplace (target) ? tr ("could not replace {0}", { target.getFullPathName() }) : inUseMessage (target);
    return false;
}

int oggQualityIndex (juce::AudioFormat& format, int kbps)
{
    const auto options = format.getQualityOptions();
    for (int i = 0; i < options.size(); ++i)
        if (options[i].getIntValue() == kbps)
            return i;
    return juce::jmax (0, options.size() - 3);
}
} // namespace

// --- Round 190jb: exports with the live plugin instances (LiveExportHold) ----------------------------------------------

namespace
{
std::weak_ptr<LiveExportHold>& openHold()
{
    static std::weak_ptr<LiveExportHold> hold; // (message thread)
    return hold;
}

bool songHostsPlugins (const Song& song)
{
    for (const auto& c : song.channels)
        if (c.instrument == InstrumentKind::plugin || c.instrument == InstrumentKind::patcher)
            return true;
    for (const auto& m : song.mixer)
        for (const auto& fx : m.effects)
            if (fx.kind == EffectKind::plugin || fx.kind == EffectKind::patcher)
                return true;
    return false;
}

// the hosted plugins inside a Patcher's graph (and its Patchers'), with their adapters' owners
void hostedInGraph (patcher::Graph* graph, std::vector<std::pair<std::shared_ptr<void>, std::pair<PluginInstrument*, PluginEffect*>>>& out)
{
    if (graph == nullptr)
        return;
    for (int n = 0; n < graph->nodeCount(); ++n)
    {
        auto effect = graph->effectAt (n);
        auto instrument = graph->instrumentAt (n);
        if (auto* p = dynamic_cast<PluginEffect*> (effect.get()))
            out.push_back ({ effect, { nullptr, p } });
        if (auto* p = dynamic_cast<PluginInstrument*> (instrument.get()))
            out.push_back ({ instrument, { p, nullptr } });
        hostedInGraph (patcher::graphOf (effect.get()), out);
        hostedInGraph (patcher::graphOf (instrument.get()), out);
    }
}
} // namespace

std::shared_ptr<LiveExportHold> LiveExportHold::current()
{
    return openHold().lock();
}

std::shared_ptr<LiveExportHold> LiveExportHold::open (AudioEngine& live)
{
    if (auto h = current(); h != nullptr)
        return &h->live == &live ? h : nullptr;
    // (nothing to lend: the export goes as before, the live engine's own silence during renders included)
    if (! songHostsPlugins (live.getSong()) || ! live.holdForExport())
        return nullptr;
    std::shared_ptr<LiveExportHold> h (new LiveExportHold (live));
    openHold() = h;
    return h;
}

bool LiveExportHold::claim() noexcept
{
    auto expected = false;
    return claimed.compare_exchange_strong (expected, true);
}

void LiveExportHold::unclaim() noexcept
{
    claimed.store (false);
}

void LiveExportHold::note (const std::shared_ptr<void>& keep, PluginInstrument* instrument, PluginEffect* effect)
{
    auto* plugin = instrument != nullptr ? &instrument->getInstance() : &effect->getInstance();
    for (const auto& u : units)
        if (u.plugin == plugin)
            return; // (lent before: its state before the first export is the one to restore)
    Unit u;
    u.keep = keep;
    u.plugin = plugin;
    u.instrument = instrument;
    u.effect = effect;
    u.rate = plugin->getSampleRate();
    u.state = instrument != nullptr ? instrument->captureState() : effect->captureState();
    units.push_back (std::move (u));
}

namespace
{
// round 192a: a plugin of a Patcher whose separate process ended
bool anyEnded (const std::vector<std::pair<std::shared_ptr<void>, std::pair<PluginInstrument*, PluginEffect*>>>& inside)
{
    return std::any_of (inside.begin(), inside.end(), [] (const auto& unit) {
        const auto& [instrument, effect] = unit.second;
        return isSandboxedPluginDead (instrument != nullptr ? instrument->getInstance() : effect->getInstance());
    });
}
} // namespace

bool LiveExportHold::fitRate (double sampleRate, PluginInstrument* instrument, PluginEffect* effect)
{
    auto& plugin = instrument != nullptr ? instrument->getInstance() : effect->getInstance();
    if (plugin.getSampleRate() == sampleRate)
        return true;
    // (LYNX's own extra: an export at another rate than the device's; FL renders at the device's. The running instance
    // is prepared at the export's rate and back afterwards; one that does not take it is not lent)
    const auto before = plugin.getSampleRate();
    if (instrument != nullptr ? instrument->changeRate (sampleRate) : effect->changeRate (sampleRate))
        return true;
    if (instrument != nullptr)
        instrument->changeRate (before);
    else
        effect->changeRate (before);
    return false;
}

std::shared_ptr<Instrument> LiveExportHold::lendInstrument (const ChannelDef& channel, double sampleRate)
{
    const auto& song = live.getSong();
    auto at = song.channels.size();
    for (std::size_t i = 0; i < song.channels.size() && at == song.channels.size(); ++i)
        if (song.channels[i].instance.id == channel.instance.id)
            at = i;
    if (at == song.channels.size() || song.channels[at].instrument != channel.instrument)
    {
        refusal = "channel " + lynx::utf8text::toJuce (channel.name) + ": not in the live project";
        return nullptr;
    }
    const auto& mine = song.channels[at];
    auto unit = live.getChannelInstrument ((int) at);
    // round 190kx: an audio clip channel edited in an ARA plugin renders with the live instance (its edits as they are now)
    if (channel.instrument == InstrumentKind::audioClip && channel.ara.active())
    {
        if (auto* host = live.getAraHost(); host != nullptr && juce::MessageManager::existsAndIsCurrentThread())
            host->flush(); // (round 190xk: region moves still held after a drag are in the render)
        if (! AraHost::isAraInstrument (unit.get()) || ara::effectiveLink (song, (int) at) != channel.ara // (round 190oq: or its ARA insert's)
            || live.getTransport().sampleRate.load() != sampleRate)
        {
            refusal = "channel " + lynx::utf8text::toJuce (channel.name) + ": ARA plugin not lent";
            return nullptr;
        }
        return unit;
    }
    if (channel.instrument == InstrumentKind::plugin)
    {
        auto* p = dynamic_cast<PluginInstrument*> (unit.get());
        // (round 192a: nor one whose process ended or was given up on: the export makes one of its own, with its last state.
        // Lent, it was silent in the file, or its set-up never ended and every export was refused until it was reloaded)
        if (p == nullptr || p->hasCrashed() || isSandboxedPluginDead (p->getInstance()) || mine.plugin.id != channel.plugin.id)
        {
            refusal = "channel " + lynx::utf8text::toJuce (channel.name) + ": no running plugin";
            return nullptr;
        }
        note (unit, p, nullptr); // (its state and rate before the export, before fitRate changes the rate)
        if (! fitRate (sampleRate, p, nullptr))
        {
            refusal = "channel " + lynx::utf8text::toJuce (channel.name) + ": the plugin does not take " + juce::String (sampleRate) + " Hz";
            return nullptr;
        }
        return unit;
    }
    // a Patcher: lent whole when it hosts plugins, has the same structure and runs at the export's rate
    std::vector<std::pair<std::shared_ptr<void>, std::pair<PluginInstrument*, PluginEffect*>>> inside;
    hostedInGraph (patcher::graphOf (unit.get()), inside);
    if (inside.empty() || anyEnded (inside) || ! patcher::sameStructure (mine.patcher, channel.patcher) || live.getTransport().sampleRate.load() != sampleRate)
    {
        refusal = "channel " + lynx::utf8text::toJuce (channel.name) + ": Patcher not lent";
        return nullptr;
    }
    for (const auto& [keep, adapter] : inside)
        note (keep, adapter.first, adapter.second);
    return unit;
}

std::shared_ptr<Effect> LiveExportHold::lendEffect (const EffectSlot& slot, double sampleRate)
{
    const auto& song = live.getSong();
    int track = -1, index = -1;
    for (std::size_t t = 0; t < song.mixer.size() && track < 0; ++t)
        for (std::size_t i = 0; i < song.mixer[t].effects.size(); ++i)
            if (song.mixer[t].effects[i].instance.id == slot.instance.id)
            {
                track = (int) t;
                index = (int) i;
                break;
            }
    if (track < 0 || song.mixer[(std::size_t) track].effects[(std::size_t) index].kind != slot.kind)
    {
        refusal = "effect " + lynx::utf8text::toJuce (slot.plugin.name) + ": not in the live project";
        return nullptr;
    }
    const auto& mine = song.mixer[(std::size_t) track].effects[(std::size_t) index];
    auto unit = live.getEffect (track, index);
    if (slot.kind == EffectKind::plugin)
    {
        auto* p = dynamic_cast<PluginEffect*> (unit.get());
        if (p == nullptr || p->hasCrashed() || isSandboxedPluginDead (p->getInstance()) || mine.plugin.id != slot.plugin.id) // (round 192a: as above)
        {
            refusal = "effect " + lynx::utf8text::toJuce (slot.plugin.name) + ": no running plugin";
            return nullptr;
        }
        note (unit, nullptr, p);
        if (! fitRate (sampleRate, nullptr, p))
        {
            refusal = "effect " + lynx::utf8text::toJuce (slot.plugin.name) + ": the plugin does not take " + juce::String (sampleRate) + " Hz";
            return nullptr;
        }
        return unit;
    }
    std::vector<std::pair<std::shared_ptr<void>, std::pair<PluginInstrument*, PluginEffect*>>> inside;
    hostedInGraph (patcher::graphOf (unit.get()), inside);
    if (inside.empty() || anyEnded (inside) || ! patcher::sameStructure (mine.patcher, slot.patcher) || live.getTransport().sampleRate.load() != sampleRate)
    {
        refusal = "effect slot: Patcher not lent";
        return nullptr;
    }
    for (const auto& [keep, adapter] : inside)
        note (keep, adapter.first, adapter.second);
    return unit;
}

juce::String LiveExportHold::notStartedAgain (AudioEngine& made) const
{
    using Inside = std::vector<std::pair<std::shared_ptr<void>, std::pair<PluginInstrument*, PluginEffect*>>>;
    // every hosted plugin of a unit: itself, or the ones in a Patcher
    const auto pluginsOf = [] (const auto& unit) {
        Inside all;
        if (auto* in = dynamic_cast<PluginInstrument*> (unit.get()))
            all.push_back ({ unit, { in, nullptr } });
        else if (auto* fx = dynamic_cast<PluginEffect*> (unit.get()))
            all.push_back ({ unit, { nullptr, fx } });
        else
            hostedInGraph (patcher::graphOf (unit.get()), all);
        return all;
    };
    // the name of the first one of a unit whose process ended, or that crashed
    const auto endedIn = [] (const Inside& all) -> juce::String {
        for (const auto& [keep, adapter] : all)
        {
            const auto& [in, fx] = adapter;
            auto& plugin = in != nullptr ? in->getInstance() : fx->getInstance();
            if ((in != nullptr ? in->hasCrashed() : fx->hasCrashed()) || isSandboxedPluginDead (plugin))
                return plugin.getName();
        }
        return {};
    };
    const auto& song = live.getSong();
    const auto& copy = made.getSong();
    for (std::size_t i = 0; i < song.channels.size(); ++i)
    {
        const auto before = pluginsOf (live.getChannelInstrument ((int) i));
        const auto name = endedIn (before);
        for (std::size_t c = 0; c < copy.channels.size() && name.isNotEmpty(); ++c)
            if (copy.channels[c].instance.id == song.channels[i].instance.id && ! copy.channels[c].muted
                && pluginsOf (made.getChannelInstrument ((int) c)).size() < before.size())
                return name;
    }
    for (std::size_t t = 0; t < song.mixer.size(); ++t)
        for (std::size_t i = 0; i < song.mixer[t].effects.size(); ++i)
        {
            const auto before = pluginsOf (live.getEffect ((int) t, (int) i));
            const auto name = endedIn (before);
            for (std::size_t u = 0; u < copy.mixer.size() && name.isNotEmpty(); ++u)
                for (std::size_t e = 0; e < copy.mixer[u].effects.size(); ++e)
                    if (copy.mixer[u].effects[e].instance.id == song.mixer[t].effects[i].instance.id && copy.mixer[u].effects[e].enabled
                        && pluginsOf (made.getEffect ((int) u, (int) e)).size() < before.size())
                        return name;
        }
    return {};
}

LiveExportHold::~LiveExportHold()
{
    // every plugin lent goes back as it was: its rate, its real-time mode, its state (the export's automation and its
    // start values moved its parameters), reset as FL resets a plugin ("Reset plugin when FL Studio resets"), and the
    // live engine plays again. Message thread (the jobs and their holders are deleted there).
    auto restore = [units = std::move (units), engine = &live]() mutable {
        const auto patientUntil = juce::Time::getMillisecondCounterHiRes() + 1000.0; // (for all of them)
        for (auto& u : units)
        {
            auto* in = u.instrument;
            auto* fx = u.effect;
            if (in != nullptr ? in->hasCrashed() : fx->hasCrashed())
                continue;
            if (u.plugin->getSampleRate() != u.rate)
                in != nullptr ? (void) in->changeRate (u.rate) : (void) fx->changeRate (u.rate);
            if (u.plugin->isNonRealtime())
                in != nullptr ? in->setRenderMode (false) : fx->setRenderMode (false);
            // (round 192a: a plugin in a separate process is on its way back to real time; it takes a few ms. One that takes
            // long, as after Cancel, is not read, which would hold this thread for 10 s: its state is only sent, in its order)
            auto setUp = pluginSetUp (*u.plugin);
            for (; setUp == PluginSetUp::waiting && juce::Time::getMillisecondCounterHiRes() < patientUntil; setUp = pluginSetUp (*u.plugin))
                juce::Thread::sleep (1);
            if (u.state.has_value() && setUp == PluginSetUp::waiting)
            {
                const ScopedStatePatience patience (StatePatience::background);
                in != nullptr ? (void) in->restoreState (*u.state) : (void) fx->restoreState (*u.state);
            }
            else if (u.state.has_value())
                if (const auto now = in != nullptr ? in->captureState() : fx->captureState(); ! now.has_value() || *now != *u.state) // (round 191p: not read: put back)
                    in != nullptr ? (void) in->restoreState (*u.state) : (void) fx->restoreState (*u.state);
            in != nullptr ? in->resetForExport() : fx->resetForExport();
        }
        units.clear();
        engine->releaseAfterExport();
    };
    auto* mm = juce::MessageManager::getInstanceWithoutCreating();
    if (mm == nullptr || mm->isThisTheMessageThread())
        restore();
    else
        juce::MessageManager::callAsync (std::move (restore));
}

bool ExportJob::pluginNotReady() const
{
    return engine != nullptr && engine->getLastRenderStats().notReady.isNotEmpty();
}

int ExportJob::livePlugins() const noexcept
{
    return hold != nullptr && engine != nullptr ? hold->lentPlugins() : 0;
}

double exportMusicSeconds (const Song& song, const Options& options)
{
    std::int64_t musicTicks = 0, loopTicks = 0;
    const auto copy = makeRenderSong (song, options, 0, musicTicks, loopTicks);
    return copy.secondsForTicks (musicTicks);
}

ExportJob::ExportJob (const Song& song, const ExportSettings& s, const juce::File& file)
    : ExportJob (song, s.toOptions(), file)
{
}

ExportJob::ExportJob (const Song& project, const Options& o, const juce::File& file)
    : engine (std::make_unique<AudioEngine> (false)),
      options (clamped (o)),
      output (file),
      title (project.info.title),
      artist (project.info.author)
{
    // Freeze (round 190ay): a frozen channel whose audio is out of date renders live — never the old audio in a bounce
    // (and where the render does not play the song's timeline as it is, every frozen channel does)
    const auto timelineKept = options.range == Range::song && options.loops <= 1 && ! project.playlist.empty();
    const auto song = sessionpack::freshForExport (project, timelineKept, &thawedForExport);
    // duration integrating tempo automation; the tail at the tempo of the song's end
    std::int64_t musicTicks = 0, loopTicks = 0;
    const auto tailTicks = tailTicksFor (song, options, musicTicks, loopTicks);
    auto copy = makeRenderSong (song, options, tailTicks, musicTicks, loopTicks);
    musicSeconds = copy.secondsForTicks (musicTicks);
    loopSeconds = copy.secondsForTicks (loopTicks);
    extras = wavExtras (song, options, options.sampleRate); // FL's extra data (markers, loop, tempo) for WAV files

    // rate before setSong: instruments and plugins are created already prepared for it
    engine->getTransport().sampleRate.store (options.sampleRate);
    // round 190jb: with the Export window's hold open, the render plays the live engine's running plugins (FL)
    if (juce::MessageManager::existsAndIsCurrentThread())
        if (auto h = LiveExportHold::current(); h != nullptr && h->claim())
        {
            hold = std::move (h);
            auto* lender = hold.get();
            engine->setLiveUnits ([lender] (const ChannelDef& c, double rate) { return lender->lendInstrument (c, rate); },
                                  [lender] (const EffectSlot& e, double rate) { return lender->lendEffect (e, rate); });
        }
    engine->setParallelSampleDecode (false); // (round 190la, QA-10: the song's samples are decoded already)
    // round 190my (DF-82; REA 190my R1, live check 190my A2): FL's render runs the same per-track process as playback,
    // with the Current track on the Mixer's selection — and its render window selects the Master when it opens (FormShow
    // FUN_00c51750 → FUN_00c4d0b0; the Mixer title turned "Mixer - Master", Fruity Balance at -inf on C silenced every
    // export whatever was selected before). So a render plays C on the Master's output.
    if (mixerops::currentTrack (copy) > 0)
        engine->setCurrentTrackSource (0);
    engine->setSong (std::move (copy));
    // round 192a: a plugin that ended while the project was open and does not start again is named, not missing in the file unsaid
    // (one that was missing when the project was opened was named then)
    if (juce::MessageManager::existsAndIsCurrentThread())
        if (const auto h = LiveExportHold::current(); h != nullptr)
            engine->refuseRenderWithout (h->notStartedAgain (*engine));
}

ExportJob::ExportJob (const Song& project, const Options& o, const juce::File& file, NoEngine)
    : options (clamped (o)),
      output (file),
      title (project.info.title),
      artist (project.info.author)
{
    // what the constructor above works out, without the engine (round 190gj: a file of a StemPass)
    const auto timelineKept = options.range == Range::song && options.loops <= 1 && ! project.playlist.empty();
    const auto song = sessionpack::freshForExport (project, timelineKept, &thawedForExport);
    std::int64_t musicTicks = 0, loopTicks = 0;
    const auto tailTicks = tailTicksFor (song, options, musicTicks, loopTicks);
    const auto copy = makeRenderSong (song, options, tailTicks, musicTicks, loopTicks);
    musicSeconds = copy.secondsForTicks (musicTicks);
    loopSeconds = copy.secondsForTicks (loopTicks);
    extras = wavExtras (song, options, options.sampleRate);
}

ExportJob::ExportJob (AudioEngine& liveEngine, const Options& o, const juce::File& file)
    : options (clamped (realtimeOptions (o, liveEngine.getTransport().sampleRate.load()))),
      output (file),
      title (liveEngine.getSong().info.title),
      artist (liveEngine.getSong().info.author)
{
    live = &liveEngine;
    // round 192f (discussion #577): the sound comes at the device's own rate, whatever the window's list has. clamped()
    // took the nearest of the list, so at 384 kHz the file said 192 kHz and played at half speed
    if (const auto rate = liveEngine.getTransport().sampleRate.load(); rate > 0.0)
        options.sampleRate = rate;
    const auto& song = liveEngine.getSong();
    std::int64_t musicTicks = 0, loopTicks = 0;
    const auto copy = makeRenderSong (song, options, 0, musicTicks, loopTicks);
    musicSeconds = copy.secondsForTicks (musicTicks);
    loopSeconds = copy.secondsForTicks (loopTicks);
    extras = wavExtras (song, options, options.sampleRate);
    // where the range starts in the song (the selection: the loop region, as makeRenderSong cuts it)
    startTick = options.range == Range::selection && song.hasLoop() ? (double) song.loopStart : 0.0;
}

Options ExportJob::realtimeOptions (Options o, double deviceRate)
{
    if (deviceRate > 0.0)
        o.sampleRate = deviceRate; // (the device plays at its own rate)
    if (o.range == Range::pattern)
        o.range = Range::song;
    o.loops = 1;
    o.stems = Stems::none;
    o.masterEffects = true;
    o.insertEffects = true;
    o.hqAllPlugins = false;  // (the playback quality: what you hear)
    o.pluginWarmUp = false;  // (the plugins are already running)
    o.disableMaxPolyphony = false;
    return o;
}

bool ExportJob::runRealtime (const std::function<bool (double)>& progress, juce::String& error)
{
    if (! formatsWritable (options, error))
        return false;
    for (const auto f : formatsOf (options))
        if (const auto file = fileOfFormat (options, output, f); ! canReplace (file))
        {
            error = inUseMessage (file);
            return false;
        }

    auto onMessageThread = [] (std::function<void()> f) {
        auto* mm = juce::MessageManager::getInstanceWithoutCreating();
        if (mm == nullptr || mm->isThisTheMessageThread())
            f();
        else
            mm->callFunctionOnMessageThread ([] (void* p) -> void* { (*static_cast<std::function<void()>*> (p))(); return nullptr; }, &f);
    };

    // (round 192a2: once the plugins that load beside LYNX's window are there; the progress window says which one it waits for)
    juce::String started;
    {
        AudioEngine::BounceWait wait;
        wait.rate = options.sampleRate;
        const juce::ScopeGuard shown { [] { AudioEngine::setRenderWaitsFor ({}); } };
        for (;;)
        {
            onMessageThread ([this, &started, &wait] { started = live->startRealtimeBounce (startTick, &wait); });
            if (started.isNotEmpty() || ! wait.loading)
                break;
            AudioEngine::setRenderWaitsFor (wait.plugin);
            if (progress && ! progress (0.0))
            {
                error = "cancelled";
                return false;
            }
            juce::Thread::sleep (40);
        }
    }
    if (started.isNotEmpty())
    {
        error = started;
        return false;
    }

    const auto rate = options.sampleRate;
    const auto latency = (std::int64_t) live->bounceLatency();
    const auto trim = options.trimPdc ? latency : 0;
    const auto music = (std::int64_t) std::llround (musicSeconds * rate);
    const auto maxTail = options.tail == TailMode::cut ? 0 : (std::int64_t) (options.maxTailSeconds * rate);
    const auto expected = latency + music + maxTail;
    std::vector<float> left, right;
    left.reserve ((std::size_t) expected + 65536);
    right.reserve ((std::size_t) expected + 65536);

    constexpr float silence = 3.0e-5f; // ~ -90 dB, as the offline render's tail
    std::int64_t quiet = 0, checked = 0;
    auto cancelled = false, stopped = false, deviceGone = false;
    // (round 192e, issue #493: the audio device stopped on the way, or sends nothing for 3 s while the song plays: the
    // export ends with a word and no file, instead of waiting for frames that never come)
    std::int64_t framesBefore = -1;
    auto stillSince = juce::Time::getMillisecondCounterHiRes();
    auto notPlaying = 0; // (round 192a: looks in a row, see bounceStillPlaying)
    juce::String lost;   // (round 192a: a plugin whose process went down on the way: silence in the file)
    auto deaths = pluginSandboxDeathCount();
    const auto look = [&] {
        if (const auto n = pluginSandboxDeathCount(); n != deaths)
        {
            deaths = n;
            onMessageThread ([this, &lost] { lost = live->bounceLostPlugin(); });
        }
        return lost.isNotEmpty();
    };
    for (;;)
    {
        juce::Thread::sleep (40);
        live->pullRealtimeBounce (left, right);
        const auto frames = (std::int64_t) left.size();
        // the tail: half a second of silence after the music ends it (as the offline render)
        for (; checked < frames; ++checked)
            if (checked >= latency + music)
                quiet = std::abs (left[(std::size_t) checked]) < silence && std::abs (right[(std::size_t) checked]) < silence ? quiet + 1 : 0;
        const auto tailDone = frames >= latency + music && (maxTail == 0 || quiet > (std::int64_t) (rate * 0.5) || frames >= expected);
        if (look() || tailDone)
            break;
        if (progress && ! progress (juce::jlimit (0.0, 1.0, (double) frames / (double) juce::jmax<std::int64_t> (1, expected))))
        {
            cancelled = true;
            break;
        }
        notPlaying = live->bounceStillPlaying() ? 0 : notPlaying + 1;
        if (notPlaying >= 3)
        {
            stopped = true;
            break;
        }
        if (frames != framesBefore || live->getTransport().linkWaiting.load()) // (a start waiting for a Link session's phase sends nothing yet)
            framesBefore = frames, stillSince = juce::Time::getMillisecondCounterHiRes();
        if (live->bounceDeviceStopped() || juce::Time::getMillisecondCounterHiRes() - stillSince > 3000.0)
        {
            deviceGone = true;
            break;
        }
    }
    const auto dropouts = live->bounceDropouts();
    onMessageThread ([this] { live->finishRealtimeBounce(); });

    if (lost.isNotEmpty())
    {
        error = tr ("{0} did not get ready, so the export was stopped.", { lost });
        return false;
    }
    if (cancelled)
    {
        error = "cancelled";
        return false;
    }
    if (stopped)
    {
        error = tr ("Playback was stopped during the real-time export");
        return false;
    }
    if (deviceGone)
    {
        error = tr ("The audio device stopped during the real-time export, so the export was stopped and no file was written.");
        return false;
    }

    // keep: the latency's silence trimmed, the music, and the tail as far as it went
    auto end = std::min<std::int64_t> ((std::int64_t) left.size(), maxTail == 0 ? latency + music : expected);
    left.resize ((std::size_t) end);
    right.resize ((std::size_t) end);
    left.erase (left.begin(), left.begin() + (std::ptrdiff_t) std::min<std::int64_t> (trim, end));
    right.erase (right.begin(), right.begin() + (std::ptrdiff_t) std::min<std::int64_t> (trim, end));
    if (dropouts > 0)
        notice = tr ("{0} audio dropout(s) happened during the real-time export: listen to the file (a larger buffer size helps)",
                     { juce::String (dropouts) });
    if (progress)
        progress (1.0);
    return writeBuffered (left, right, error);
}

ExportJob::~ExportJob()
{
    // (round 190jb: the engine, which holds the lent units, goes first; then the hold may give them back)
    engine.reset();
    if (hold != nullptr)
        hold->unclaim();
}

namespace
{
// why a render gave nothing: the user cancelled it, or (round 192a) a plugin did not get ready
juce::String noRenderReason (const AudioEngine& engine)
{
    const auto name = engine.getLastRenderStats().notReady;
    return name.isEmpty() ? juce::String ("cancelled") : tr ("{0} did not get ready, so the export was stopped.", { name });
}
} // namespace

// (round 192b) the files being written, for ExportJob::deleteUnfinishedFiles
namespace
{
struct UnfinishedFile
{
    struct All
    {
        std::mutex lock;
        std::vector<juce::File> files;
    };
    static All& all()
    {
        static auto* const list = new All(); // (never deleted: a job may outlive the statics)
        return *list;
    }
    explicit UnfinishedFile (juce::File f) : file (std::move (f))
    {
        const std::lock_guard<std::mutex> hold (all().lock);
        all().files.push_back (file);
        writeList();
    }
    ~UnfinishedFile()
    {
        const std::lock_guard<std::mutex> hold (all().lock);
        auto& files = all().files;
        if (const auto it = std::find (files.begin(), files.end(), file); it != files.end())
            files.erase (it);
        writeList();
    }
    // this process's list, one path per line, empty when nothing is being written (the lock is held). Written a moment later by the
    // settings' own thread: no export waits for the disk
    static void writeList()
    {
        const auto list = platform::settingsFile (listName + juce::String (crashguard::processId()) + "-" + juce::String ((juce::int64) crashguard::processStartTime()) + ".txt");
        juce::StringArray paths;
        for (const auto& f : all().files)
            paths.add (f.getFullPathName());
        safewrite::replaceWithTextLater (list, paths.joinIntoString ("\n"));
    }
    static constexpr const char* listName = "unfinished-exports-";
    UnfinishedFile (const UnfinishedFile&) = delete;
    UnfinishedFile& operator= (const UnfinishedFile&) = delete;
    const juce::File file;
};
} // namespace

void ExportJob::deleteUnfinishedFiles()
{
    const std::lock_guard<std::mutex> hold (UnfinishedFile::all().lock);
    for (const auto& file : UnfinishedFile::all().files)
        file.deleteFile();
}

void ExportJob::deleteFilesLeftBehind()
{
    const auto folder = platform::settingsFile ("crash-history.log").getParentDirectory();
    for (const auto& list : folder.findChildFiles (juce::File::findFiles, false, juce::String (UnfinishedFile::listName) + "*.txt"))
    {
        const auto ids = juce::StringArray::fromTokens (list.getFileNameWithoutExtension().fromFirstOccurrenceOf (UnfinishedFile::listName, false, false), "-", {});
        if (ids.size() != 2 || (std::uint32_t) ids[0].getLargeIntValue() == crashguard::processId()
            || crashguard::processRunning ((std::uint32_t) ids[0].getLargeIntValue(), (std::uint64_t) ids[1].getLargeIntValue()))
            continue; // (this LYNX, or another one that runs now)
        juce::StringArray kept;
        for (const auto& path : juce::StringArray::fromLines (list.loadFileAsString()))
        {
            if (! juce::File::isAbsolutePath (path))
                continue;
            // (only a name LYNX gave: <name>_temp<hexadecimal>.<extension>, juce::TemporaryFile)
            const juce::File file (path);
            const auto number = file.getFileNameWithoutExtension().fromLastOccurrenceOf ("_temp", false, false);
            if (! file.getFileName().contains ("_temp") || number.isEmpty() || ! number.containsOnly ("0123456789abcdef") || ! file.existsAsFile())
                continue;
            const auto gone = file.deleteFile();
            if (! gone)
                kept.add (path); // (tried again at the next start)
            const auto what = (gone ? "deleted an unfinished export: " : "could not delete an unfinished export: ") + path;
            crashguard::note (gone ? "deleted an unfinished export" : "could not delete an unfinished export"); // (no path in what a report may send)
            folder.getChildFile ("crash-history.log").appendText (juce::Time::getCurrentTime().toISO8601 (true) + "  " + what + "\n");
        }
        if (kept.isEmpty())
            list.deleteFile();
        else
            safewrite::replaceWithText (list, kept.joinIntoString ("\n") + "\n");
    }
}

struct ExportJob::Sink
{
    AudioEngine::RenderOptions render;
    bool streaming = false;
    std::unique_ptr<juce::TemporaryFile> temp;
    std::unique_ptr<UnfinishedFile> unfinished;
    std::unique_ptr<juce::AudioFormatWriter> writer;
    std::vector<float> left, right;
    // (round 190rm) the file stream's own failures (a full disk): the FLAC, MP3-less, Ogg and AIFF writers ignore them, so
    // a cut file "exported"; checked when the writer is closed
    std::shared_ptr<safewrite::StreamState> state = std::make_shared<safewrite::StreamState>();
};

static std::atomic<int> jobsRunning { 0 };
bool ExportJob::anyRunning() noexcept { return jobsRunning.load() > 0; }

bool ExportJob::run (const std::function<bool (double)>& progress, juce::String& error)
{
    struct Running
    {
        Running() noexcept { ++jobsRunning; }
        ~Running() { --jobsRunning; }
    };
    const Running running;
    // rollup 0.1.28 (REA 190hb action 3, FL's rule): the PC does not sleep during an export, and an offline render's
    // thread runs below normal priority so the desktop stays usable (its workers do too: AudioEngine's offline pool)
    const powerhints::KeepAwake awake;
    if (live != nullptr)
        return runRealtime (progress, error);
    const powerhints::BelowNormalPriority background;
    if (options.channels == Channels::hardwareOutputs)
        return runHardwareOutputs (progress, error);
    if (options.channels == Channels::masterChannels && surround::layoutOf (engine->getSong().masterChannels) > 2)
        return runMasterChannels (progress, error); // (round 190ya; a stereo Master: the stereo mix below)

    Sink sink;
    if (! openSink (sink, error))
        return false;
    sink.render.progress = progress;
    const auto rendered = engine->renderOffline (sink.render);
    const auto ok = closeSink (sink, rendered, error);
    if (rendered < 0.0f)
        error = noRenderReason (*engine);
    return ok;
}

// Issue #289 (round 190sw): the hardware outputs as one file. One render, as the mix's (the same length, tail and PDC trim);
// each block's device-channel buses and the Master go to their channels (core/HardwareOutput.h hardwareExportLayout). WAV,
// FLAC (up to 8 channels) or AIFF; the dither (when chosen) runs per channel; normalising and the mastering chain are left
// out (they act on a stereo mix).
bool ExportJob::runHardwareOutputs (const std::function<bool (double)>& progress, juce::String& error)
{
    const auto layout = hardwareExportLayout (engine->getSong(), HardwareOutput::maxChannels);
    const auto formatOk = options.format == exportopts::Format::wav || options.format == exportopts::Format::aiff
                          || (options.format == exportopts::Format::flac && layout.channels <= 8);
    if (! formatOk)
    {
        error = tr ("The hardware outputs export writes WAV or AIFF files (FLAC up to 8 channels): choose one of them");
        return false;
    }
    if (! formatsWritable (options, error))
        return false;
    if (! canReplace (output))
    {
        error = inUseMessage (output);
        return false;
    }

    std::vector<std::vector<float>> data ((std::size_t) layout.channels);
    AudioEngine::RenderOptions render;
    render.seconds = musicSeconds;
    render.sampleRate = options.sampleRate;
    render.tailSeconds = tailSecondsFor (options);
    render.trimPdc = options.trimPdc;
    render.hqAllPlugins = options.hqAllPlugins;
    render.interpolation = options.resampling; // (round 190zb_c: FL's Quality › Resampling)
    render.pluginWarmUp = options.pluginWarmUp;
    render.exactSamples = exactFrames;
    render.keepOvers = true;
    render.progress = progress;
    render.hardware = [&data, &layout] (const juce::AudioBuffer<float>& master, const HardwareOutput& buses, std::int64_t done, int n, std::int64_t trim) {
        const auto skip = (int) juce::jlimit<std::int64_t> (0, n, trim - done);
        const auto m = n - skip;
        if (m <= 0)
            return;
        for (int c = 0; c < layout.channels; ++c)
        {
            auto& d = data[(std::size_t) c];
            const auto at = d.size();
            d.resize (at + (std::size_t) m, 0.0f);
            if (const auto* w = buses.written (c))
                std::copy (w + skip, w + n, d.begin() + (std::ptrdiff_t) at);
        }
        if (layout.masterFirst >= 0)
        {
            const auto [first, count] = outputChannelsOf (layout.masterFirst, layout.masterMode);
            auto* a = data[(std::size_t) first].data() + data[(std::size_t) first].size() - (std::size_t) m;
            auto* b = count > 1 ? data[(std::size_t) first + 1].data() + data[(std::size_t) first + 1].size() - (std::size_t) m : nullptr;
            addToOutput (master.getReadPointer (0, skip), master.getReadPointer (juce::jmin (1, master.getNumChannels() - 1), skip), layout.masterMode, a, b, m);
        }
    };
    const auto rendered = engine->renderOffline (render);
    if (rendered < 0.0f)
    {
        error = noRenderReason (*engine);
        return false;
    }

    return writeChannelsFile (data, {}, error);
}

// (round 190ya, from runHardwareOutputs) the dither per channel, the peak, then the file
bool ExportJob::writeChannelsFile (std::vector<std::vector<float>>& data, const juce::AudioChannelSet& layout, juce::String& error)
{
    auto frames = data.empty() ? (std::size_t) 0 : data.front().size();
    for (const auto& d : data)
        frames = std::min (frames, d.size());
    writtenFrames = (std::int64_t) frames;
    peak = 0.0f;
    const auto bits = fileBits (options);
    for (auto& d : data)
    {
        if (usesDither (options))
        {
            Dither dither (bits, (DitherKind) exportopts::ditherKindOf (options.dither), options.sampleRate); // (round 190zu-C: the kind)
            for (std::size_t done = 0; done < frames; done += 512)
                dither.process (d.data() + done, (int) std::min<std::size_t> (512, frames - done), 0);
        }
        for (std::size_t i = 0; i < frames; ++i)
            peak = juce::jmax (peak, std::abs (d[i]));
    }
    // issue #508 (round 190yr): the silence at the start, in front of every channel (exact zeros)
    if (const auto lead = (std::size_t) leadFrames (options, options.sampleRate); lead > 0)
    {
        for (auto& d : data)
        {
            d.resize (frames);
            d.insert (d.begin(), lead, 0.0f);
        }
        frames += lead;
    }

    juce::TemporaryFile temp (output);
    const UnfinishedFile unfinished (temp.getFile());
    std::unique_ptr<juce::AudioFormat> format;
    if (options.format == exportopts::Format::flac)
        format = std::make_unique<juce::FlacAudioFormat>();
    else if (options.format == exportopts::Format::aiff)
        format = std::make_unique<juce::AiffAudioFormat>();
    else
        format = std::make_unique<juce::WavAudioFormat>();
    auto state = std::make_shared<safewrite::StreamState>();
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<safewrite::CheckedFileStream> (temp.getFile(), state);
    if (state->failed)
    {
        error = tr ("could not create {0}", { output.getFullPathName() });
        return false;
    }
    const auto channelCount = (int) data.size();
    std::unique_ptr<juce::AudioFormatWriter> writer (
        layout.size() == channelCount && options.format == exportopts::Format::wav
            ? format->createWriterFor (stream.get(), options.sampleRate, layout, bits, {}, 0)
            : format->createWriterFor (stream.get(), options.sampleRate, (unsigned int) channelCount, bits, {},
                                       options.format == exportopts::Format::flac ? options.flacLevel : 0));
    if (writer == nullptr)
    {
        error = utf8 ("the format does not accept these settings");
        return false;
    }
    stream.release();
    std::vector<const float*> pointers;
    for (const auto& d : data)
        pointers.push_back (d.data());
    const auto ok = writer->writeFromFloatArrays (pointers.data(), channelCount, (int) frames);
    writer.reset();
    if (state->failed)
    {
        error = tr ("Not written: {0}. {1} was not changed.", { tr (state->reason), output.getFileName() });
        return false;
    }
    // round 190yw: the Project info's LIST/INFO (only that: these files never carried FL's markers / loop)
    if (! ok || (extraData && options.format == exportopts::Format::wav
                 && ! exportopts::appendWavChunks (temp.getFile().getFullPathName().toStdString(), exportopts::wavInfoChunk (fileExtras().info))))
    {
        error = tr ("could not write {0}", { output.getFullPathName() });
        return false;
    }
    return replaceTarget (temp, output, error);
}

exportopts::WavExtras ExportJob::fileExtras() const
{
    auto x = extras;
    if (! wavInfo)
        x.info = {};
    else
#ifdef JUCE_APPLICATION_VERSION_STRING
        x.info.software = std::string ("LYNX SHARE ") + JUCE_APPLICATION_VERSION_STRING;
#else
        x.info.software = "LYNX SHARE";
#endif
    return x;
}

// Issue #289 (round 190ya): the N-channel Master's channels as one file. One render, as the mix's; channels 1-2 are the
// Master's output, channels 3… its buses after its first output (unfolded: the render's hardware path). WAV gets the
// layout's speaker mask, the channels in the mask's order (core/Surround.h); FLAC (up to 8) and AIFF the Master's order.
// The dither (when chosen) runs per channel; normalising and the mastering chain are left out (stereo processes).
bool ExportJob::runMasterChannels (const std::function<bool (double)>& progress, juce::String& error)
{
    const auto& song = engine->getSong();
    const auto channels = surround::layoutOf (song.masterChannels);
    const auto formatOk = options.format == exportopts::Format::wav || options.format == exportopts::Format::aiff
                          || (options.format == exportopts::Format::flac && channels <= 8);
    if (! formatOk)
    {
        error = tr ("The Master channels export writes WAV or AIFF files (FLAC up to 8 channels): choose one of them");
        return false;
    }
    if (! formatsWritable (options, error))
        return false;
    if (! canReplace (output))
    {
        error = inUseMessage (output);
        return false;
    }
    const auto target = song.mixer.empty() ? outputDefault : song.mixer[0].outputChannel;
    const auto first = target == outputDefault ? 0 : target; // (−1: the Master has no output: channels 3… stay silent)

    std::vector<std::vector<float>> data ((std::size_t) channels);
    AudioEngine::RenderOptions render;
    render.seconds = musicSeconds;
    render.sampleRate = options.sampleRate;
    render.tailSeconds = tailSecondsFor (options);
    render.trimPdc = options.trimPdc;
    render.hqAllPlugins = options.hqAllPlugins;
    render.interpolation = options.resampling; // (round 190zb_c: FL's Quality › Resampling)
    render.pluginWarmUp = options.pluginWarmUp;
    render.exactSamples = exactFrames;
    render.keepOvers = true;
    render.progress = progress;
    render.hardware = [&data, channels, first] (const juce::AudioBuffer<float>& master, const HardwareOutput& buses, std::int64_t done, int n, std::int64_t trim) {
        const auto skip = (int) juce::jlimit<std::int64_t> (0, n, trim - done);
        const auto m = n - skip;
        if (m <= 0)
            return;
        for (int c = 0; c < channels; ++c)
        {
            auto& d = data[(std::size_t) c];
            const auto at = d.size();
            d.resize (at + (std::size_t) m, 0.0f);
            const float* w = c < 2 ? master.getReadPointer (juce::jmin (c, master.getNumChannels() - 1), skip)
                                   : first >= 0 ? buses.written (first + c) : nullptr;
            if (w != nullptr)
                std::copy (w + (c < 2 ? 0 : skip), w + (c < 2 ? m : n), d.begin() + (std::ptrdiff_t) at);
        }
    };
    const auto rendered = engine->renderOffline (render);
    if (rendered < 0.0f)
    {
        error = noRenderReason (*engine);
        return false;
    }
    juce::AudioChannelSet layout;
    if (options.format == exportopts::Format::wav)
    {
        // the file lists its channels in the order of the mask's bits (WAVE_FORMAT_EXTENSIBLE); JUCE's channel types are
        // those bits + 1
        std::vector<std::vector<float>> ordered ((std::size_t) channels);
        for (int f = 0; f < channels; ++f)
            ordered[(std::size_t) f] = std::move (data[(std::size_t) surround::fileChannelSource (channels, f)]);
        data = std::move (ordered);
        const auto mask = surround::channelMask (channels);
        for (int bit = 0; bit < 32; ++bit)
            if ((mask & (1u << bit)) != 0)
                layout.addChannel ((juce::AudioChannelSet::ChannelType) (bit + 1));
    }
    return writeChannelsFile (data, layout, error);
}

bool ExportJob::openSink (Sink& sink, juce::String& error)
{
    auto& render = sink.render;
    render.seconds = musicSeconds;
    render.sampleRate = options.sampleRate;
    render.tailSeconds = tailSecondsFor (options);
    render.trimPdc = options.trimPdc; // the latency as reported after the plugins' warm-up
    render.hqAllPlugins = options.hqAllPlugins;
    render.interpolation = options.resampling; // (round 190zb_c: FL's Quality › Resampling)
    render.pluginWarmUp = options.pluginWarmUp;
    render.exactSamples = exactFrames; // (round 190gh: every stem as long as the mix)
    writtenFrames = 0;

    if (! formatsWritable (options, error))
        return false;
    for (const auto f : formatsOf (options))
        if (const auto file = fileOfFormat (options, output, f); ! canReplace (file))
        {
            error = inUseMessage (file);
            return false;
        }

    // streaming straight into the file when nothing needs the whole render first (the classic WAV/FLAC/OGG export)
    // (MP3 and M4A encode the whole render at the end: their encoders' rates may differ from the render's)
    sink.streaming = options.format != exportopts::Format::mp3 && options.format != exportopts::Format::aac && options.channels == Channels::stereo && ! options.normalize && ! options.master
                     && options.tail == TailMode::leave && formatsOf (options).size() == 1;

    if (! sink.streaming)
    {
        const auto expected = (std::size_t) ((musicSeconds + render.tailSeconds) * options.sampleRate) + 4096;
        sink.left.reserve (expected);
        sink.right.reserve (expected);
        render.keepOvers = true; // normalising comes after; each file's writer / dither clamps what still goes over
        render.capture = [&sink] (const float* l, const float* r, int n) {
            sink.left.insert (sink.left.end(), l, l + n);
            sink.right.insert (sink.right.end(), r, r + n);
        };
        return true;
    }

    std::unique_ptr<juce::AudioFormat> format;
    int quality = 0;
    const auto bits = fileBits (options);

    if (options.format == exportopts::Format::flac)
    {
        format = std::make_unique<juce::FlacAudioFormat>();
        quality = options.flacLevel;
    }
    else if (options.format == exportopts::Format::ogg)
    {
        format = std::make_unique<juce::OggVorbisAudioFormat>();
        quality = oggQualityIndex (*format, options.oggKbps);
    }
    else if (options.format == exportopts::Format::aiff)
        format = std::make_unique<juce::AiffAudioFormat>();
    else
        format = std::make_unique<juce::WavAudioFormat>();

    sink.temp = std::make_unique<juce::TemporaryFile> (output);
    sink.unfinished = std::make_unique<UnfinishedFile> (sink.temp->getFile());
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<safewrite::CheckedFileStream> (sink.temp->getFile(), sink.state);

    if (sink.state->failed)
    {
        error = tr ("could not create {0}", { output.getFullPathName() });
        return false;
    }

    sink.writer.reset (format->createWriterFor (stream.get(), options.sampleRate, 2, bits, {}, quality));

    if (sink.writer == nullptr)
    {
        error = utf8 ("the format does not accept these settings");
        return false;
    }

    stream.release(); // now owned by the writer
    // issue #508 (round 190yr): the silence at the start, written before the render streams in (exact zeros, no dither)
    if (const auto lead = leadFrames (options, options.sampleRate); lead > 0)
    {
        std::vector<float> zeros ((std::size_t) std::min<std::int64_t> (lead, 8192), 0.0f);
        const float* both[] = { zeros.data(), zeros.data() };
        for (std::int64_t done = 0; done < lead;)
        {
            const auto n = (int) std::min<std::int64_t> ((std::int64_t) zeros.size(), lead - done);
            if (! sink.writer->writeFromFloatArrays (both, 2, n))
            {
                error = tr ("could not write {0}", { output.getFullPathName() });
                return false;
            }
            done += n;
        }
    }
    render.output = sink.writer.get();
    render.capture = [this] (const float*, const float*, int n) { writtenFrames += n; };
    render.ditherBits = usesDither (options) ? bits : 0;
    render.keepOvers = options.format == exportopts::Format::wav && bits == 32; // 32-bit float WAV keeps overs, as FL
    render.ditherShaping = options.dither == DitherMode::shaped;
    render.ditherKind = exportopts::ditherKindOf (options.dither); // (round 190zu-C)
    return true;
}

bool ExportJob::closeSink (Sink& sink, float renderedPeak, juce::String& error)
{
    if (! sink.streaming)
    {
        if (renderedPeak < 0.0f)
        {
            error = "cancelled";
            return false;
        }
        return writeBuffered (sink.left, sink.right, error);
    }

    peak = renderedPeak;
    sink.writer.reset(); // closes the file (the WAV header is finalized here)

    if (renderedPeak < 0.0f)
    {
        error = "cancelled"; // (the temporary file goes away; an older file of that name stays)
        return false;
    }
    if (const auto& state = sink.state; state->failed)
    {
        error = tr ("Not written: {0}. {1} was not changed.", { tr (state->reason), output.getFileName() });
        return false;
    }
    if (extraData && options.format == exportopts::Format::wav && ! appendWavExtras (sink.temp->getFile().getFullPathName().toStdString(), fileExtras(), options.sampleRate))
    {
        error = tr ("could not write {0}", { output.getFullPathName() });
        return false;
    }

    return replaceTarget (*sink.temp, output, error);
}

bool ExportJob::writeBuffered (std::vector<float>& left, std::vector<float>& right, juce::String& error)
{
    // tail, then normalising (the peak of what is kept), then mono; dither per file (each format has its own bits)
    applyTail (left, right, options.tail == TailMode::leave ? 0 : (std::int64_t) std::llround (musicSeconds * options.sampleRate), options.tail);
    if (exactFrames > 0 && options.tail == TailMode::leave) // (round 190gh: a stem as long as the mix)
    {
        left.resize ((std::size_t) exactFrames, 0.0f);
        right.resize ((std::size_t) exactFrames, 0.0f);
    }
    writtenFrames = (std::int64_t) left.size();

    if (options.master) // round 168e: File › Export › Master... (LYNX's own mastering, core/Mastering.h)
    {
        mastering::Settings m;
        m.targetLufs = options.masterLufs;
        const auto r = mastering::process (left, right, options.sampleRate, m);
        info = tr ("Mastered: {0} LUFS → {1} LUFS, true peak {2} dBTP",
                     { juce::String (r.inputLufs, 1), juce::String (r.outputLufs, 1), juce::String (r.outputTruePeakDb, 1) });
    }

    const auto frames = (int) left.size();
    if (options.normalize && ! options.master)
    {
        float p = 0.0f;
        for (int i = 0; i < frames; ++i)
            p = juce::jmax (p, std::abs (left[(std::size_t) i]), std::abs (right[(std::size_t) i]));
        const auto gain = normalizeGain (p);
        juce::FloatVectorOperations::multiply (left.data(), gain, frames);
        juce::FloatVectorOperations::multiply (right.data(), gain, frames);
    }

    const auto channels = channelCount (options.channels);
    toChannels (left.data(), right.data(), frames, options.channels);

    // FL writes every ticked format from the one render (REA round 139): the first file is `output`, the others the
    // same name with their extension (and, issue #483, their own values of the format's wildcards)
    peak = 0.0f;
    for (const auto f : formatsOf (options))
    {
        auto o = options;
        o.format = f;
        const auto file = fileOfFormat (options, output, f); // (issue #483: each format fills its own name)
        std::vector<float> dl, dr;
        float* l = left.data();
        float* r = right.data();
        if (usesDither (o))
        {
            dl = left;
            dr = right;
            l = dl.data();
            r = dr.data();
            Dither dither (fileBits (o), (DitherKind) exportopts::ditherKindOf (o.dither), o.sampleRate); // (round 190zu-C: the kind)
            constexpr int block = 512; // the same block order as a streamed render
            for (int done = 0; done < frames; done += block)
            {
                const auto n = juce::jmin (block, frames - done);
                dither.process (l + done, n, 0);
                if (channels == 2)
                    dither.process (r + done, n, 1);
            }
        }

        for (int i = 0; i < frames; ++i)
            peak = juce::jmax (peak, std::abs (l[i]), channels == 2 ? std::abs (r[i]) : 0.0f);

        // issue #508 (round 190yr): the silence at the start goes in front of the dithered music (exact zeros)
        if (const auto lead = (std::size_t) leadFrames (o, o.sampleRate); lead > 0)
        {
            std::vector<float> ll (lead, 0.0f), lr (lead, 0.0f);
            ll.insert (ll.end(), l, l + frames);
            lr.insert (lr.end(), r, r + frames);
            if (! writeFile (o, file, ll.data(), lr.data(), (int) ll.size(), channels, error))
                return false;
            continue;
        }
        if (! writeFile (o, file, l, r, frames, channels, error))
            return false;
    }
    return true;
}

bool ExportJob::writeFile (const Options& o, const juce::File& file, float* left, float* right, int frames, int channels, juce::String& error)
{
    // round 192f (discussion #577): MP3, Ogg and M4A have no rate above 192 kHz. Only a real-time bounce of a device at such
    // a rate comes here with one: halved until it fits
    if (! carriesRate (o.format, o.sampleRate))
    {
        auto half = o;
        half.sampleRate = o.sampleRate * 0.5;
        auto l = decimate (std::vector<float> (left, left + frames), o.sampleRate, 2);
        auto r = channels == 2 ? decimate (std::vector<float> (right, right + frames), o.sampleRate, 2) : l;
        return writeFile (half, file, l.data(), r.data(), (int) l.size(), channels, error);
    }

    juce::TemporaryFile temp (file);
    const UnfinishedFile unfinished (temp.getFile());

    if (o.format == exportopts::Format::mp3)
    {
        Mp3Encoder encoder;
        std::string message;
        if (! encoder.open ((int) o.sampleRate, (int) mp3SampleRate (o.sampleRate), channels, o.mp3Kbps, message, title, artist, o.mp3Vbr)) // (VBR: round 190yw)
        {
            error = utf8 (message.c_str());
            return false;
        }

        std::vector<std::uint8_t> bytes;
        bytes.reserve ((std::size_t) (frames / o.sampleRate * o.mp3Kbps * 125.0) + 65536);
        constexpr int block = 8192;
        for (int done = 0; done < frames; done += block)
            encoder.encode (left + done, right + done, juce::jmin (block, frames - done), bytes);
        encoder.finish (bytes);

        if (juce::String why; ! safewrite::writeData (temp.getFile(), bytes.data(), bytes.size(), why)) // (round 190rm: checked)
        {
            error = tr ("Not written: {0}. {1} was not changed.", { tr (why), file.getFileName() });
            return false;
        }
        return replaceTarget (temp, file, error);
    }

    if (o.format == exportopts::Format::aac)
    {
        // M4A (owner decision D5): the system's AAC encoder (engine/AacEncoder.h) at 44.1 / 48 kHz — a render at
        // 88.2 / 96 / 176.4 / 192 kHz is brought down by halving (exportopts::decimate)
        if (! aac::available())
        {
            error = utf8 (aac::unavailableReason().c_str());
            return false;
        }
        const auto factor = aacDecimation (o.sampleRate);
        if (factor <= 0)
        {
            error = tr ("M4A files take 44100 or 48000 Hz (or a multiple of it); this export is at {0} Hz", { juce::String ((int) o.sampleRate) });
            return false;
        }
        std::vector<float> dl, dr;
        const float* l = left;
        const float* r = channels == 2 ? right : left;
        auto n = (long long) frames;
        if (factor > 1)
        {
            dl = decimate (std::vector<float> (left, left + frames), o.sampleRate, factor);
            if (channels == 2)
                dr = decimate (std::vector<float> (right, right + frames), o.sampleRate, factor);
            l = dl.data();
            r = channels == 2 ? dr.data() : l;
            n = (long long) dl.size();
        }
        std::string message;
        if (! aac::encode (temp.getFile().getFullPathName().toStdString(), l, r, n, channels, (int) aacSampleRate (o.sampleRate), o.aacKbps, message))
        {
            error = utf8 (message.c_str());
            return false;
        }
        return replaceTarget (temp, file, error);
    }

    std::unique_ptr<juce::AudioFormat> format;
    int quality = 0;
    if (o.format == exportopts::Format::flac)
    {
        format = std::make_unique<juce::FlacAudioFormat>();
        quality = o.flacLevel;
    }
    else if (o.format == exportopts::Format::ogg)
    {
        format = std::make_unique<juce::OggVorbisAudioFormat>();
        quality = oggQualityIndex (*format, o.oggKbps);
    }
    else if (o.format == exportopts::Format::aiff)
        format = std::make_unique<juce::AiffAudioFormat>();
    else
        format = std::make_unique<juce::WavAudioFormat>();

    auto state = std::make_shared<safewrite::StreamState>(); // (round 190rm: the stream's own failures, checked at the end)
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<safewrite::CheckedFileStream> (temp.getFile(), state);
    if (state->failed)
    {
        error = tr ("could not create {0}", { file.getFullPathName() });
        return false;
    }

    std::unique_ptr<juce::AudioFormatWriter> writer (
        format->createWriterFor (stream.get(), o.sampleRate, (unsigned int) channels, fileBits (o), {}, quality));
    if (writer == nullptr)
    {
        error = utf8 ("the format does not accept these settings");
        return false;
    }
    stream.release();

    float* data[2] = { left, right };
    juce::AudioBuffer<float> view (data, channels, frames);
    const auto ok = writer->writeFromAudioSampleBuffer (view, 0, frames);
    writer.reset();

    if (state->failed)
    {
        error = tr ("Not written: {0}. {1} was not changed.", { tr (state->reason), file.getFileName() });
        return false;
    }
    if (! ok || (extraData && o.format == exportopts::Format::wav && ! appendWavExtras (temp.getFile().getFullPathName().toStdString(), fileExtras(), o.sampleRate)))
    {
        error = tr ("could not write {0}", { file.getFullPathName() });
        return false;
    }
    return replaceTarget (temp, file, error);
}
// --- "Split mixer tracks" in one render (round 190gj) ----------------------------------------------------------------

struct StemPass::Out
{
    Target target;
    std::unique_ptr<ExportJob> job; // the file's writing (no engine of its own)
    exportopts::StemTap plan;       // (a stem)
    std::unique_ptr<exportopts::StemMixer> mixer;
    std::unique_ptr<ExportJob::Sink> sink;
    std::unique_ptr<RenderStream> stream;
    Result result = Result::separate;
    juce::String error, why;
    bool inPass = false; // made by this render (until it turns out it cannot be)
    bool pending = false; // its length is the mix's, found during the render (round 190gh)
    float peak = 0.0f;

    // this file leaves the pass: its own render makes it
    void leave (const juce::String& reason)
    {
        inPass = false;
        result = Result::separate;
        why = reason;
        if (sink != nullptr)
        {
            sink->writer.reset();
            sink.reset(); // (the temporary file goes)
        }
        stream.reset();
    }
};

struct StemPass::Shared final : AudioEngine::RenderOptions::Shared
{
    Shared (StemPass& p, AudioEngine& e, std::function<bool (double)> progressFn) : pass (p), engine (e), progress (std::move (progressFn)) {}

    void start (int latency) override
    {
        std::vector<int> channelLatency;
        std::vector<std::vector<int>> slotLatency;
        engine.getPublishedLatencies (channelLatency, slotLatency);
        const auto& song = engine.getSong(); // the song this render plays
        const auto tracks = std::max<int> (1, (int) song.mixer.size());
        taps.capacity = AudioEngine::renderBlockSize;
        taps.wanted.assign ((std::size_t) tracks, 0);
        taps.data.assign ((std::size_t) tracks, {});

        // hosted plugins see the size of the blocks they are given; LYNX's own units do not (round 190gh: a render is
        // the same in blocks of any size)
        for (const auto& c : song.channels)
            hosted = hosted || c.instrument == InstrumentKind::plugin || c.instrument == InstrumentKind::patcher;
        for (const auto& m : song.mixer)
            for (const auto& fx : m.effects)
                hosted = hosted || fx.kind == EffectKind::plugin || fx.kind == EffectKind::patcher;

        // round 190gh: the stems get the mix's length; not known yet, it is measured on this render's own mix (as the
        // mix file's own render would end), and the stems keep back what may lie past it until then
        AudioEngine::RenderOptions mix;
        mix.seconds = pass.main->musicSeconds;
        mix.sampleRate = pass.options.sampleRate;
        mix.tailSeconds = tailSecondsFor (pass.options);
        mix.trimPdc = pass.options.trimPdc;
        const auto measuring = pass.sameLength && pass.mixLength < 0;
        if (measuring)
        {
            measure = std::make_unique<RenderStream> (AudioEngine::streamSetup (mix, latency));
            longest = measure->getSetup().totalSamples;
        }
        const auto mixTrim = AudioEngine::streamSetup (mix, latency).trim;

        for (auto& o : pass.outs)
        {
            if (! o->inPass)
                continue;
            auto stemLatency = latency;
            if (o->target.track > 0)
            {
                o->plan = exportopts::planStemTap (song, o->target.track, channelLatency, slotLatency, pass.options.sampleRate);
                if (! o->plan.ok)
                {
                    o->leave (lynx::utf8text::toJuce (o->plan.why));
                    continue;
                }
                stemLatency = o->plan.latency;
            }
            o->sink = std::make_unique<ExportJob::Sink>();
            juce::String error;
            if (! o->job->openSink (*o->sink, error))
            {
                o->leave ({});
                o->result = Result::failed;
                o->error = error;
                continue;
            }
            auto setup = AudioEngine::streamSetup (o->sink->render, stemLatency);
            o->pending = measuring && o->target.track > 0;
            if (o->pending)
                setup.holdBack = std::max<std::int64_t> (0, mixTrim - setup.trim) + AudioEngine::renderBlockSize;
            o->stream = std::make_unique<RenderStream> (std::move (setup));
            longest = std::max (longest, o->stream->getSetup().totalSamples);
            if (o->target.track > 0)
            {
                o->mixer = std::make_unique<exportopts::StemMixer> (o->plan);
                taps.wanted[0] = 1; // the Master's own channels
                for (const auto& in : o->plan.inputs)
                    taps.wanted[(std::size_t) in.track] = 1;
            }
        }
        for (std::size_t t = 0; t < taps.wanted.size(); ++t)
            if (taps.wanted[t] != 0)
                taps.data[t].assign ((std::size_t) taps.capacity * 2, 0.0f);
        outL.assign ((std::size_t) taps.capacity, 0.0f);
        outR.assign ((std::size_t) taps.capacity, 0.0f);
        scratch.setSize (2, taps.capacity);
        engine.setRenderTaps (&taps);
    }

    int nextBlock (std::int64_t done) override
    {
        if (cancelled)
            return 0;
        int most = measure != nullptr ? measure->blockAt (done, AudioEngine::renderBlockSize) : 0, least = most;
        for (auto& o : pass.outs)
            if (o->inPass && o->stream != nullptr)
                if (const auto n = o->stream->blockAt (done, AudioEngine::renderBlockSize); n > 0)
                {
                    most = std::max (most, n);
                    least = least == 0 ? n : std::min (least, n);
                }
        // a file whose own render ends inside a block that the others still need whole: its render's last block is
        // shorter. LYNX's own units make the same samples in it (round 190gh); hosted plugins may not: with them, that
        // file gets its own render
        if (least != most && hosted)
            for (auto& o : pass.outs)
                if (o->inPass && o->stream != nullptr && o->stream->blockAt (done, AudioEngine::renderBlockSize) != most
                    && o->stream->blockAt (done, AudioEngine::renderBlockSize) > 0)
                    o->leave ("its render ends inside a block");
        return most;
    }

    void block (const juce::AudioBuffer<float>& raw, std::int64_t done, int n) override
    {
        std::vector<const float*> left, right;
        for (auto& o : pass.outs)
        {
            if (! o->inPass || o->stream == nullptr || o->stream->blockAt (done, AudioEngine::renderBlockSize) <= 0)
                continue;
            if (o->target.track == 0)
            {
                // the song's own mix: the graph's output as it is
                for (int ch = 0; ch < 2; ++ch)
                    scratch.copyFrom (ch, 0, raw, ch, 0, n);
                juce::AudioBuffer<float> view (scratch.getArrayOfWritePointers(), 2, n);
                o->stream->block (view, done, n);
                continue;
            }
            left.clear();
            right.clear();
            for (const auto& in : o->plan.inputs)
            {
                left.push_back (taps.left (in.track));
                right.push_back (taps.right (in.track));
            }
            o->mixer->mix (taps.left (0), taps.right (0), left.data(), right.data(), outL.data(), outR.data(), n);
            // what the stem render's neutral Master and the graph do after: a gain of exactly 1, and the preview's
            // silence added at the graph's output (which turns −0 into +0)
            for (int i = 0; i < n; ++i)
            {
                outL[(std::size_t) i] += 0.0f;
                outR[(std::size_t) i] += 0.0f;
            }
            float* channels[2] = { outL.data(), outR.data() };
            juce::AudioBuffer<float> view (channels, 2, n);
            o->stream->block (view, done, n);
        }
        if (measure != nullptr && measure->blockAt (done, AudioEngine::renderBlockSize) > 0)
        {
            for (int ch = 0; ch < 2; ++ch)
                scratch.copyFrom (ch, 0, raw, ch, 0, n);
            juce::AudioBuffer<float> view (scratch.getArrayOfWritePointers(), 2, n);
            measure->block (view, done, n);
            if (measure->hasEnded())
                found (measure->keptFrames());
        }
        for (std::size_t t = 0; t < taps.wanted.size(); ++t)
            if (taps.wanted[t] != 0)
                std::fill (taps.data[t].begin(), taps.data[t].end(), 0.0f);

        if (progress && (++blocks % 32) == 0 && ! progress ((double) done / (double) std::max<std::int64_t> (1, longest)))
            cancelled = true;
    }

    // the mix's length is known: the stems end there (a silent mix: as before round 190gh, its own render each)
    void found (std::int64_t frames)
    {
        pass.mixLength = frames;
        measure.reset();
        for (auto& o : pass.outs)
        {
            if (! o->inPass || ! o->pending)
                continue;
            o->pending = false;
            if (frames <= 0)
            {
                o->leave ("a silent mix");
                continue;
            }
            o->job->setExactFrames (frames);
            o->stream->setTotal (o->stream->getSetup().trim + frames);
        }
    }

    StemPass& pass;
    AudioEngine& engine;
    std::function<bool (double)> progress;
    std::unique_ptr<RenderStream> measure; // the mix, measured for its length (round 190gh)
    bool hosted = false;
    RackRenderer::RenderTaps taps;
    juce::AudioBuffer<float> scratch;
    std::vector<float> outL, outR;
    std::int64_t longest = 0;
    int blocks = 0;
    bool cancelled = false;
};

StemPass::StemPass (const Song& song, const Options& o, const std::vector<Target>& targets, bool sameLengthFiles, std::int64_t knownLength)
    : options (clamped (o)),
      sameLength (sameLengthFiles),
      mixLength (sameLengthFiles ? knownLength : -1)
{
    // the one render plays the song with its solos cleared (each stem render clears them); the song's own mix comes
    // from it only when the song has none
    const auto solo = std::any_of (song.mixer.begin(), song.mixer.end(), [] (const MixerTrack& m) { return m.solo; });
    masterInPass = ! solo;
    auto shared = song;
    for (auto& m : shared.mixer)
        m.solo = false;
    main = std::make_unique<ExportJob> (shared, options, targets.empty() ? juce::File() : targets.front().file);

    for (const auto& t : targets)
    {
        auto out = std::make_unique<Out>();
        out->target = t;
        if (t.track > 0 || (t.track == 0 && masterInPass))
        {
            out->job.reset (new ExportJob (t.track > 0 ? makeBounceSong (song, t.track) : song, options, t.file, ExportJob::NoEngine {}));
            out->inPass = true;
            // round 190gh: a stem as long as the mix (until it is measured, as long as the mix can be)
            if (sameLength && t.track > 0)
                out->job->setExactFrames (mixLength >= 0 ? mixLength
                                                         : (std::int64_t) (main->musicSeconds * options.sampleRate)
                                                               + (std::int64_t) (tailSecondsFor (options) * options.sampleRate) + 1);
        }
        else
            out->why = t.track == 0 ? "a solo" : "not an insert";
        outs.push_back (std::move (out));
    }
}

StemPass::~StemPass() = default;

void StemPass::setExtraData (bool on) noexcept
{
    for (auto& o : outs)
        if (o->job != nullptr)
            o->job->setExtraData (on);
}

AudioEngine& StemPass::getEngine() noexcept { return main->getEngine(); }

bool StemPass::run (const std::function<bool (double)>& progress, juce::String& error)
{
    if (std::none_of (outs.begin(), outs.end(), [] (const std::unique_ptr<Out>& o) { return o->inPass; }))
        return true;
    // rollup 0.1.28: the pass is an offline render as ExportJob::run's (REA 190hb action 3): no sleep meanwhile, this
    // thread below normal priority (the pass engine's workers too: an engine without a device)
    const powerhints::KeepAwake awake;
    const powerhints::BelowNormalPriority background;

    for (auto& o : outs) // (as each file's own render checks first)
        if (o->inPass)
            for (const auto f : formatsOf (options))
                if (const auto file = fileOfFormat (options, o->target.file, f); ! canReplace (file))
                {
                    o->leave ({});
                    o->result = Result::failed;
                    o->error = inUseMessage (file);
                    break;
                }

    auto& engine = main->getEngine();
    Shared shared (*this, engine, progress);
    AudioEngine::RenderOptions render;
    render.seconds = main->musicSeconds;
    render.sampleRate = options.sampleRate;
    render.progress = progress; // (the plugin warm-up's)
    render.tailSeconds = tailSecondsFor (options);
    render.trimPdc = options.trimPdc;
    render.hqAllPlugins = options.hqAllPlugins;
    render.interpolation = options.resampling; // (round 190zb_c: FL's Quality › Resampling)
    render.pluginWarmUp = options.pluginWarmUp;
    render.shared = &shared;
    const auto rendered = engine.renderOffline (render);
    engine.setRenderTaps (nullptr);

    if (rendered < 0.0f || shared.cancelled)
    {
        for (auto& o : outs)
            if (o->inPass)
                o->leave ({});
        error = noRenderReason (engine);
        return false;
    }

    for (auto& o : outs)
    {
        if (! o->inPass)
            continue;
        juce::String e;
        if (o->job->closeSink (*o->sink, o->stream->getPeak(), e))
        {
            o->result = Result::written;
            o->peak = o->job->getPeak();
        }
        else
        {
            o->result = Result::failed;
            o->error = e;
        }
        o->sink.reset();
        o->stream.reset();
        o->inPass = false;
    }
    return true;
}

StemPass::Result StemPass::result (std::size_t i) const noexcept { return i < outs.size() ? outs[i]->result : Result::failed; }
juce::String StemPass::getError (std::size_t i) const { return i < outs.size() ? outs[i]->error : juce::String(); }
juce::String StemPass::whySeparate (std::size_t i) const { return i < outs.size() ? outs[i]->why : juce::String(); }
float StemPass::getPeak (std::size_t i) const noexcept { return i < outs.size() ? outs[i]->peak : 0.0f; }

namespace
{
// FL's "Record <insert> to" file of an insert (round 167a): a track render writes there; none = File()
juce::File recordToFile (const Song& song, int t)
{
    if (t <= 0 || t >= (int) song.mixer.size())
        return {};
    const auto path = lynx::utf8text::toJuce (song.mixer[(std::size_t) t].recordTo);
    return path.isNotEmpty() && juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
}

// the files of one render set: the full mix when asked, then one per channel or insert (ui/ExportDialog's StemsThread
// before round 190gj)
void addStemItems (StemPlan& plan, int set, const Song& from, const Options& o, const juce::File& base, const std::vector<int>& onlyTracks,
                   const juce::String& prefix)
{
    const auto ext = extension (o.format);
    const auto baseName = base.getFileNameWithoutExtension().toStdString();
    // (round 190ri: a "$track" name of two inserts called the same gets "_2"; one file would overwrite the other)
    auto file = [&] (int number, const std::string& name) {
        auto f = base.getSiblingFile (lynx::utf8text::toJuce (stemFileName (baseName, number, name, ext)));
        const auto used = [&plan] (const juce::File& x) { return std::any_of (plan.items.begin(), plan.items.end(), [&x] (const StemPlan::Item& i) { return i.file == x; }); };
        for (int n = 2; used (f); ++n)
            f = base.getSiblingFile (lynx::utf8text::toJuce (stemFileName (baseName, number, name, "")) + "_" + juce::String (n) + ext);
        return f;
    };

    if (o.stemsIncludeMaster) // (round 190ri: with "$track" in the name the full mix was called "...$track.wav")
        plan.items.push_back ({ prefix + juce::String ("Master"), exportnaming::hasStemWildcard (baseName) ? file (0, "Master") : base, set, 0, from, o });

    // round 190vt (QW-F10): FL's "Current" box, the Current track's stem (its own render: core/ExportOptions.h currentStemSong)
    if (includesCurrentStem (from, o))
    {
        const auto c = mixerops::currentTrack (from);
        plan.items.push_back ({ prefix + juce::String ("Current"), file (c, from.mixer[(std::size_t) c].name), set, -1, currentStemSong (from, o.currentSource), o });
    }

    if (o.stems == Stems::channels || o.stems == Stems::channelsDry)
        for (auto c : stemChannels (from, o.range))
            plan.items.push_back ({ prefix + lynx::utf8text::toJuce (from.channels[(std::size_t) c].name), file (c + 1, from.channels[(std::size_t) c].name), set,
                                    -1, makeChannelStemSong (from, c, o.stems == Stems::channelsDry), o });
    else
        for (auto t : stemTracks (from, onlyTracks))
            plan.items.push_back ({ prefix + lynx::utf8text::toJuce (from.mixer[(std::size_t) t].name),
                                    ! onlyTracks.empty() && recordToFile (from, t) != juce::File() ? recordToFile (from, t).withFileExtension (ext)
                                                                                                   : file (t, from.mixer[(std::size_t) t].name),
                                    set, t, makeBounceSong (from, t), o });
}
} // namespace

std::vector<juce::File> filesOfExport (const Options& options, const juce::File& main)
{
    std::vector<juce::File> files;
    for (const auto f : formatsOf (options))
        files.push_back (fileOfFormat (options, main, f, false));
    return files;
}

StemPlan planStemExport (const Song& song, const Options& options, const juce::File& base, const std::vector<int>& onlyTracks)
{
    StemPlan plan;
    // round 190ap: "One file per marker section" — each section is rendered as a time selection of the song, alone
    // ("<name> - 02 Verse.wav") or with its stems ("<name> - 02 Verse - 3 Bass.wav")
    if (exportsSections (song, options))
    {
        plan.sectioned = true;
        const auto ext = extension (options.format);
        const auto sections = exportSections (song, options); // (round 190ol: the Sections lane's or the markers')
        const auto each = sectionOptions (options);
        const auto baseName = base.getFileNameWithoutExtension().toStdString();
        for (std::size_t i = 0; i < sections.size(); ++i)
        {
            const auto name = sectionBaseName (baseName, (int) i + 1, (int) sections.size(), sections[i].name);
            const auto file = base.getSiblingFile (lynx::utf8text::toJuce (name) + ext);
            const auto part = makeSectionSong (song, sections[i]);
            plan.sets.push_back ({ part, each, each.stems != Stems::none && each.tail == TailMode::leave });
            const auto set = (int) plan.sets.size() - 1;
            if (each.stems == Stems::none)
                plan.items.push_back ({ lynx::utf8text::toJuce (sections[i].name), file, set, 0, part, each });
            else
                addStemItems (plan, set, part, each, file, onlyTracks, lynx::utf8text::toJuce (sections[i].name) + ": ");
        }
        return plan;
    }
    plan.sets.push_back ({ song, options, options.tail == TailMode::leave }); // (cut / wrap: every file is the music's length)
    addStemItems (plan, 0, song, options, base, onlyTracks, {});
    return plan;
}

int runStemExport (const StemPlan& plan, std::function<void (std::function<void()>)> post, std::function<bool()> stop,
                   const std::function<void (double)>& progress, const std::function<void (const juce::String&)>& status,
                   const std::function<void (std::size_t, bool, float)>& done, bool separate, bool extraData, StemRunStats* stats)
{
    const auto count = plan.items.size();
    const std::function<bool()> stopFn = stop ? std::move (stop) : std::function<bool()> ([] { return false; });
    std::vector<char> handled (count, 0);
    std::size_t finished = 0;
    int written = 0;
    // round 190gh (B7): each set's mix length (frames after the trim; −1 = not known yet): every other file of a set
    // whose tail rings out gets it, as FL's split render
    std::vector<std::int64_t> lengths (plan.sets.size(), -1);
    // the length of a set's mix when no render made it: a render of the mix to a temporary file
    auto probe = [&] (std::size_t s) -> std::int64_t {
        if (lengths[s] >= 0)
            return lengths[s];
        const auto& set = plan.sets[s];
        if (status)
            status (tr ("Measuring the length of the mix..."));
        auto o = set.options;
        o.format = exportopts::Format::wav;
        o.moreFormats = 0;
        o.wavBits = 16;
        const juce::TemporaryFile temp (".wav");
        MessageThreadOwned<ExportJob> slot (post, stopFn);
        auto* job = slot.create ([&set, &o, &temp] { return std::make_unique<ExportJob> (set.song, o, temp.getFile()); });
        if (job == nullptr)
            return 0;
        juce::String error;
        const auto frames = job->run ([&] (double) { return ! stopFn(); }, error) ? job->getWrittenFrames() : 0;
        slot.release();
        if (stats != nullptr)
            ++stats->alone;
        return lengths[s] = frames;
    };
    auto report = [&] (double p) {
        if (progress)
            progress (juce::jlimit (0.0, 1.0, p));
    };

    // each set's inserts (and its own mix) from one render of it
    for (std::size_t s = 0; s < plan.sets.size() && ! separate; ++s)
    {
        std::vector<std::size_t> members;
        for (std::size_t i = 0; i < count; ++i)
            if (plan.items[i].set == (int) s && plan.items[i].track >= 0)
                members.push_back (i);
        if (std::none_of (members.begin(), members.end(), [&] (std::size_t i) { return plan.items[i].track > 0; }))
            continue; // (no stem: nothing to share)

        // files that need their whole render in memory (normalise, mastering, mono, more formats, tails cut or wrapped)
        // are made together only as far as about 2 GB of it goes; streamed files have no such limit
        const auto& set = plan.sets[s];
        const auto o = clamped (set.options);
        const auto streamed = o.format != exportopts::Format::mp3 && o.format != exportopts::Format::aac && o.channels == Channels::stereo && ! o.normalize && ! o.master
                              && o.tail == TailMode::leave && formatsOf (o).size() == 1;
        const auto seconds = exportMusicSeconds (set.song, o) + tailSecondsFor (o);
        const auto bytesEach = std::max (1.0, seconds * o.sampleRate * 2.0 * sizeof (float));
        const auto perPass = streamed ? members.size() : std::max<std::size_t> (1, (std::size_t) (2.0e9 / bytesEach));

        for (std::size_t first = 0; first < members.size(); first += perPass)
        {
            if (stopFn())
                return written;
            const auto last = std::min (members.size(), first + perPass);
            std::vector<StemPass::Target> targets;
            for (auto k = first; k < last; ++k)
                targets.push_back ({ plan.items[members[k]].track, plan.items[members[k]].file });
            if (status)
                status (plan.items[members[first]].name + (last - first > 1 ? " + " + juce::String ((int) (last - first - 1)) : juce::String()));

            // (a song with solos: this render is not its mix, which is measured on its own first)
            const auto solo = std::any_of (set.song.mixer.begin(), set.song.mixer.end(), [] (const MixerTrack& m) { return m.solo; });
            const auto known = set.sameLength && solo ? probe (s) : lengths[s];
            if (stopFn())
                return written;
            MessageThreadOwned<StemPass> slot (post, stopFn);
            const auto made = juce::Time::getMillisecondCounterHiRes();
            auto* pass = slot.create ([&set, &targets, extraData, known] {
                auto p = std::make_unique<StemPass> (set.song, set.options, targets, set.sameLength, known);
                p->setExtraData (extraData);
                return p;
            });
            const auto rendering = juce::Time::getMillisecondCounterHiRes();
            if (stats != nullptr)
                stats->makeMs += rendering - made;
            if (pass == nullptr)
                return written; // (cancelled)

            juce::String error;
            const auto base = (double) finished / (double) std::max<std::size_t> (1, count);
            const auto share = (double) (last - first) / (double) std::max<std::size_t> (1, count);
            const auto ok = pass->run ([&] (double p) {
                report (base + p * share);
                return ! stopFn();
            }, error);
            if (stats != nullptr)
            {
                ++stats->passes;
                stats->renderMs += juce::Time::getMillisecondCounterHiRes() - rendering;
            }
            if (! ok)
            {
                if (stats != nullptr && pass->getEngine().getLastRenderStats().notReady.isNotEmpty())
                    stats->stopped = error;
                slot.release();
                return written; // (cancelled, or a plugin did not get ready: the other files would miss it too)
            }
            if (set.sameLength && pass->getMixLength() >= 0)
                lengths[s] = pass->getMixLength();
            for (auto k = first; k < last; ++k)
            {
                const auto i = members[k];
                const auto r = pass->result (k - first);
                if (r == StemPass::Result::separate)
                {
                    if (stats != nullptr)
                        stats->why.add (plan.items[i].name + ": " + pass->whySeparate (k - first));
                    continue;
                }
                handled[i] = 1;
                ++finished;
                if (r == StemPass::Result::written)
                {
                    ++written;
                    if (stats != nullptr)
                        ++stats->inPass;
                }
                if (done)
                    done (i, r == StemPass::Result::written, pass->getPeak (k - first));
            }
            slot.release();
        }
    }

    // the rest: one render per file, as before
    for (std::size_t i = 0; i < count; ++i)
    {
        if (handled[i])
            continue;
        if (stopFn())
            break;
        const auto& item = plan.items[i];
        const auto set = (std::size_t) std::clamp (item.set, 0, (int) plan.sets.size() - 1);
        const auto mixItem = item.track == 0;
        // round 190gh: the set's length, from its mix (exported first when asked, else rendered once to find it)
        const auto exact = plan.sets[set].sameLength && ! mixItem ? std::max<std::int64_t> (0, probe (set)) : 0;
        if (status)
            status (item.name);

        MessageThreadOwned<ExportJob> slot (post, stopFn);
        const auto made = juce::Time::getMillisecondCounterHiRes();
        auto* job = slot.create ([&item, extraData, exact] {
            auto j = std::make_unique<ExportJob> (item.song, item.options, item.file);
            j->setExtraData (extraData);
            j->setExactFrames (exact);
            return j;
        });
        const auto rendering = juce::Time::getMillisecondCounterHiRes();
        if (stats != nullptr)
            stats->makeMs += rendering - made;
        if (job == nullptr)
            break; // (cancelled)

        juce::String error;
        const auto base = (double) finished / (double) std::max<std::size_t> (1, count);
        const auto ok = job->run ([&] (double p) {
            report (base + p / (double) std::max<std::size_t> (1, count));
            return ! stopFn();
        }, error);
        ++finished;
        if (ok)
            ++written;
        if (ok && mixItem && plan.sets[set].sameLength && lengths[set] < 0)
            lengths[set] = job->getWrittenFrames();
        if (stats != nullptr)
        {
            ++stats->alone;
            stats->renderMs += juce::Time::getMillisecondCounterHiRes() - rendering;
        }
        if (done)
            done (i, ok, job->getPeak());
        const auto stopped = ! ok && job->pluginNotReady();
        slot.release();
        if (stopped)
        {
            if (stats != nullptr)
                stats->stopped = error;
            break;
        }
    }
    return written;
}
} // namespace lynx
