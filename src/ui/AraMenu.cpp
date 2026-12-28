#include "ui/AraMenu.h"
#include "engine/SafeText.h"

#include "platform/Paths.h"

#include "core/AraContent.h"
#include "core/AraRegions.h"
#include "core/AudioToMidi.h"
#include "core/ProjectKey.h"
#include "engine/AraHost.h"
#include "engine/AudioEngine.h"
#include "ui/HintBar.h"
#include "ui/I18n.h"
#include "ui/PluginWindow.h"
#include "ui/ValueControl.h"

namespace lynx::aramenu
{
namespace
{
void hint (const juce::String& text, int ms = 3500)
{
    ui::Hint h;
    h.text = text;
    ui::postHint (h, ms);
}

// the plugin's binary inside a VST3 bundle (a folder), or the file itself
juce::File binaryOf (const juce::File& file)
{
    if (! file.isDirectory())
        return file;
   #if JUCE_WINDOWS
    const auto arch = juce::String ("x86_64-win");
   #elif JUCE_MAC
    const auto arch = juce::String ("MacOS");
   #elif defined(__aarch64__)
    const auto arch = juce::String ("aarch64-linux");
   #else
    const auto arch = juce::String ("x86_64-linux");
   #endif
    for (const auto& f : file.getChildFile ("Contents").getChildFile (arch).findChildFiles (juce::File::findFiles, false))
        return f;
    return {};
}

// whether the binary names VST3's ARA class category (the factory's class list is plain text in the module)
bool declaresAra (const juce::File& binary)
{
    juce::MemoryMappedFile mapped (binary, juce::MemoryMappedFile::readOnly);
    if (mapped.getData() == nullptr || mapped.getSize() == 0)
        return false;
    static const char needle[] = "ARA Main Factory Class";
    const auto* begin = static_cast<const char*> (mapped.getData());
    const auto* end = begin + mapped.getSize();
    return std::search (begin, end, needle, needle + sizeof (needle) - 1) != end;
}
} // namespace

bool openEditor (AudioEngine& engine, int clipIndex)
{
    const auto& song = engine.getSong();
    if (clipIndex < 0 || clipIndex >= (int) song.playlist.size())
        return false;
    const auto& clip = song.playlist[(std::size_t) clipIndex];
    // (round 190oq: the channel's own link, or its ARA insert's)
    const auto link = ara::effectiveLink (song, clip.channel);
    if (! link.active() || engine.getAraHost() == nullptr)
        return false;
    const auto& channel = song.channels[(std::size_t) clip.channel];
    auto* host = engine.getAraHost();
    auto* plugin = host->pluginOf (channel.uid);
    if (plugin == nullptr) // (not made yet, e.g. its sample was still loading: the host is asked once more)
    {
        engine.refreshAra();
        host = engine.getAraHost();
        plugin = host != nullptr ? host->pluginOf (channel.uid) : nullptr;
    }
    if (host == nullptr)
        return false;
    auto owner = host->ownerOf (channel.uid);
    if (plugin == nullptr || owner == nullptr)
    {
        platform::settingsFile ("ara.log").appendText (juce::Time::getCurrentTime().toString (true, true, true, true) + " no instance for "
                                                       + lynx::utf8text::toJuce (channel.name) + ": " + host->lastError() + "\n");
        hint (tr ("{0} could not be started: {1}", { lynx::utf8text::toJuce (link.pluginName), host->lastError() }));
        return false;
    }
    platform::settingsFile ("ara.log").appendText (juce::Time::getCurrentTime().toString (true, true, true, true) + " editor of "
                                                   + lynx::utf8text::toJuce (channel.name) + ": " + plugin->getName()
                                                   + (plugin->hasEditor() ? " (has an editor)" : " (no editor)") + "\n");
    PluginWindows::open (owner, *plugin, lynx::utf8text::toJuce (link.pluginName) + " - " + lynx::utf8text::toJuce (channel.name));
    host->showInEditor (channel.uid, { clip.uid });
    return true;
}

// ---- round 190yd (ledger B12) -------------------------------------------------------------------------------------------
namespace
{
// the clip's channel, its ARA plugin's name and what the plugin reads back for it (nullopt: not an ARA clip now)
struct Back
{
    int channel = -1;
    juce::String plugin, clipName;
    ara::ReadBack content;
};
std::optional<Back> readClip (AudioEngine& engine, int clipIndex)
{
    const auto& song = engine.getSong();
    if (clipIndex < 0 || clipIndex >= (int) song.playlist.size())
        return std::nullopt;
    const auto& clip = song.playlist[(std::size_t) clipIndex];
    if (clip.kind != ClipKind::audio || clip.channel < 0 || clip.channel >= (int) song.channels.size())
        return std::nullopt;
    const auto link = ara::effectiveLink (song, clip.channel);
    auto* host = engine.getAraHost();
    if (! link.active() || host == nullptr)
        return std::nullopt;
    const auto& channel = song.channels[(std::size_t) clip.channel];
    Back b;
    b.channel = clip.channel;
    b.plugin = lynx::utf8text::toJuce (link.pluginName);
    b.clipName = channel.name.empty() ? juce::File (lynx::utf8text::toJuce (channel.samplePath)).getFileNameWithoutExtension()
                                      : lynx::utf8text::toJuce (channel.name);
    b.content = host->readBack (channel.uid, clip.uid);
    return b;
}
} // namespace

void stopEditing (AudioEngine& engine, int channel)
{
    const auto& song = engine.getSong();
    if (channel < 0 || channel >= (int) song.channels.size())
        return;
    const auto& c = song.channels[(std::size_t) channel];
    auto* host = engine.getAraHost();
    if (host == nullptr || ! host->hasEdits (c.uid))
    {
        engine.setChannelAra (channel, {}, {});
        return;
    }
    const auto plugin = lynx::utf8text::toJuce (c.ara.pluginName);
    const auto name = lynx::utf8text::toJuce (c.name);
    auto options = juce::MessageBoxOptions()
                       .withIconType (juce::MessageBoxIconType::QuestionIcon)
                       .withTitle (tr ("Stop editing in {0}", { plugin }))
                       .withMessage (tr ("{0} holds edits made in {1}. If you stop editing, the clips play the unedited audio again. Undo brings the edits back.",
                                         { name, plugin }))
                       .withButton (tr ("Stop editing"))
                       .withButton (tr ("Cancel"));
    juce::AlertWindow::showAsync (options, [&engine, channel, uid = c.uid] (int result) {
        const auto& s = engine.getSong();
        // (the song may have changed meanwhile: the same channel still edited in an ARA plugin)
        if (result == 1 && channel < (int) s.channels.size() && s.channels[(std::size_t) channel].uid == uid && s.channels[(std::size_t) channel].ara.active())
            engine.setChannelAra (channel, {}, {});
    });
}

bool notesToPattern (AudioEngine& engine, int clipIndex)
{
    auto b = readClip (engine, clipIndex);
    if (! b)
        return false;
    std::vector<a2m::Note> notes;
    for (const auto& n : b->content.notes)
        if (n.pitch >= 0 && n.pitch <= 127 && n.length > 0.0)
            notes.push_back ({ n.start, n.start + n.length, n.pitch, juce::jlimit (0.05f, 1.0f, n.volume > 0.0f ? n.volume : 0.78f) });
    if (notes.empty())
    {
        hint (b->content.notesAvailable ? tr ("{0} found no notes in this clip", { b->plugin }) : tr ("{0} does not share its notes with the host", { b->plugin }), 4000);
        return false;
    }
    const auto& song = engine.getSong();
    const auto map = ara::timeMap (song);
    const auto clipStart = (double) song.playlist[(std::size_t) clipIndex].start;
    a2m::Names names;
    names.pattern = names.channel = tr ("{0} - {1} notes", { b->clipName, b->plugin }).toStdString();
    int added = -1;
    engine.editSong ([&] (Song& s) {
        added = a2m::addClipPatternAt (s, clipIndex, a2m::Mode::melody, notes, [&map, clipStart] (double seconds) { return map.ticksAt (seconds) - clipStart; }, names);
        if (added >= 0)
            s.currentPattern = added;
    });
    hint (added >= 0 ? tr ("{0} notes from {1} in a new pattern", { juce::String ((int) notes.size()), b->plugin }) : tr ("{0} found no notes in this clip", { b->plugin }));
    return added >= 0;
}

bool useTempo (AudioEngine& engine, int clipIndex)
{
    auto b = readClip (engine, clipIndex);
    if (! b)
        return false;
    const auto bpm = ara::bpmOf (b->content.tempos);
    if (bpm < 10.0 || bpm > 522.0)
    {
        hint (tr ("{0} gives no tempo for this clip", { b->plugin }), 4000);
        return false;
    }
    const auto rounded = std::round (bpm * 1000.0) / 1000.0;
    engine.editSong (undonames::Action::tempo, [rounded] (Song& s) { s.bpm = rounded; });
    hint (tr ("Project tempo: {0} BPM (from {1})", { juce::String (rounded, 3), b->plugin }));
    return true;
}

bool useKey (AudioEngine& engine, int clipIndex)
{
    auto b = readClip (engine, clipIndex);
    if (! b)
        return false;
    std::optional<projectkey::Key> key;
    for (const auto& k : b->content.keys)
        if ((key = ara::projectKeyOf (k)))
            break;
    if (! key)
    {
        hint (tr ("{0} gives no key for this clip", { b->plugin }), 4000);
        return false;
    }
    engine.editSong (undonames::Action::projectInfo, [k = *key] (Song& s) { projectkey::set (s, k); });
    hint (tr ("Project key: {0} (from {1})", { juce::String (projectkey::rootName (key->root)) + " " + tr (projectkey::shortScaleName (key->flScale)), b->plugin }));
    return true;
}

juce::String progressText (const std::vector<AraHost::Progress>& progress)
{
    if (progress.empty())
        return {};
    const auto& p = progress.front();
    auto text = progress.size() == 1 ? tr ("{0} is analysing {1}", { p.plugin, p.channel })
                                     : tr ("{0} is analysing {1} clips", { p.plugin, juce::String ((int) progress.size()) });
    float sum = 0.0f;
    bool known = true;
    for (const auto& q : progress)
    {
        known = known && q.fraction >= 0.0f;
        sum += std::max (0.0f, q.fraction);
    }
    if (known)
        text << ": " << juce::String (juce::roundToInt (100.0f * sum / (float) progress.size())) << " %";
    else
        text << "...";
    return text;
}

bool isAraSlot (AudioEngine& engine, int track, int slot)
{
    const auto& song = engine.getSong();
    return AraHost::available() && slot >= 0 && ara::araInsertSlot (song, track) == slot;
}

bool openInsertEditor (AudioEngine& engine, int track)
{
    const auto& song = engine.getSong();
    const auto slot = ara::araInsertSlot (song, track);
    if (slot < 0 || ! AraHost::available())
        return false;
    const auto& ref = song.mixer[(std::size_t) track].effects[(std::size_t) slot].plugin;
    const auto name = lynx::utf8text::toJuce ((ref.name.empty() ? ref.id : ref.name));
    const auto channels = ara::insertChannels (song, track);
    if (channels.empty())
    {
        hint (tr ("{0} (ARA): no audio clip channel is routed to this mixer track. Route one here and its clips play and are edited in {0}.", { name }), 6000);
        return true;
    }
    std::vector<std::uint64_t> uids;
    for (const auto c : channels)
        uids.push_back (song.channels[(std::size_t) c].uid);
    auto* host = engine.getAraHost();
    auto* plugin = host != nullptr ? host->pluginOf (uids.front()) : nullptr;
    if (plugin == nullptr)
    {
        engine.refreshAra();
        host = engine.getAraHost();
        plugin = host != nullptr ? host->pluginOf (uids.front()) : nullptr;
    }
    auto owner = host != nullptr ? host->ownerOf (uids.front()) : nullptr;
    if (plugin == nullptr || owner == nullptr)
    {
        hint (tr ("{0} could not be started: {1}", { name, host != nullptr ? host->lastError() : juce::String() }));
        return true;
    }
    const auto& insert = song.mixer[(std::size_t) track];
    const auto insertName = track == 0 ? tr ("Master") : (insert.name.empty() ? tr ("Insert {0}", { juce::String (track) }) : lynx::utf8text::toJuce (insert.name));
    PluginWindows::open (owner, *plugin, name + " - " + insertName);
    host->showChannelsInEditor (uids.front(), uids);
    return true;
}

void addSlotItems (juce::PopupMenu& menu, AudioEngine& engine, int track, int slot)
{
    const auto& song = engine.getSong();
    if (track < 0 || track >= (int) song.mixer.size() || slot < 0 || slot >= (int) song.mixer[(std::size_t) track].effects.size())
        return;
    const auto& fx = song.mixer[(std::size_t) track].effects[(std::size_t) slot];
    if (fx.kind != EffectKind::plugin || ! AraHost::available())
        return;
    const auto description = engine.getPluginHost().find (lynx::utf8text::toJuce (fx.plugin.id));
    if (description == nullptr || ! AraHost::isAra (*description))
        return;
    const auto routed = ara::routedAudioClipChannels (song, track);
    menu.addItem (tr ("Edit the audio clips routed here (ARA)") + (routed > 0 ? " (" + juce::String (routed) + ")" : juce::String()), true, fx.ara,
                  [&engine, track, slot, on = ! fx.ara] { setSlotAra (engine, track, slot, on); });
    addWhereItRuns (menu);
}

void setSlotAra (AudioEngine& engine, int track, int slot, bool on)
{
    engine.editSong ([track, slot, on] (Song& s) {
        if (track >= 0 && track < (int) s.mixer.size() && slot >= 0 && slot < (int) s.mixer[(std::size_t) track].effects.size())
            s.mixer[(std::size_t) track].effects[(std::size_t) slot].ara = on;
    });
    hintSlotAra (engine, track, slot, on);
}

void hintSlotAra (AudioEngine& engine, int track, int slot, bool on)
{
    const auto& song = engine.getSong();
    if (track < 0 || track >= (int) song.mixer.size() || slot >= (int) song.mixer[(std::size_t) track].effects.size())
        return;
    const auto& ref = song.mixer[(std::size_t) track].effects[(std::size_t) slot].plugin;
    const auto name = lynx::utf8text::toJuce ((ref.name.empty() ? ref.id : ref.name));
    const auto routed = ara::routedAudioClipChannels (song, track);
    if (! on)
        hint (tr ("{0} is a plain insert effect again: the routed audio clips play unedited", { name }));
    else if (routed == 0)
        hint (tr ("{0} (ARA): no audio clip channel is routed to this mixer track. Route one here and its clips play and are edited in {0}.", { name }), 6000);
    else
        hint (tr ("{0} (ARA) plays and edits the audio clips of {1} channel(s) routed here", { name, juce::String (routed) }));
}

bool araByDefault (AudioEngine& engine, int track, const PluginRef& plugin)
{
    if (! AraHost::available() || track <= 0 || plugin.id.empty())
        return false;
    const auto description = engine.getPluginHost().find (lynx::utf8text::toJuce (plugin.id));
    const auto& song = engine.getSong();
    return description != nullptr && AraHost::isAra (*description) && ara::routedAudioClipChannels (song, track) > 0
           && ara::araInsertSlot (song, track) < 0;
}

int findAraPlugins (AudioEngine& engine)
{
    auto& plugins = engine.getPluginHost();
    if (plugins.backgroundScan().running)
    {
        hint (tr ("A plugin scan is running: try again when it is done"));
        return 0;
    }
    juce::StringArray files;
    for (const auto& d : plugins.getKnownPlugins().getTypes())
        if (d.pluginFormatName == "VST3" && ! AraHost::isAra (d) && ! files.contains (d.fileOrIdentifier))
            if (declaresAra (binaryOf (juce::File (d.fileOrIdentifier))))
                files.add (d.fileOrIdentifier);
    if (files.isEmpty())
    {
        hint (AraHost::araPlugins (plugins).empty() ? tr ("No ARA plugin found among the scanned VST3 plugins") : tr ("Every ARA plugin is listed"));
        return 0;
    }
    for (const auto& f : files)
        plugins.forgetFile (f);
    plugins.startBackgroundScanOfFiles (files);
    hint (tr ("Scanning {0} ARA plugin(s)...", { juce::String (files.size()) }));
    return files.size();
}

// Round 192a (issue #556): the separate process option does not reach ARA plugins (AraHost makes them itself, here): said where
// they are picked
static void addWhereItRuns (juce::PopupMenu& menu)
{
    menu.addItem (tr ("ARA plugins always run inside LYNX SHARE's own process"), false, false, [] {});
}

juce::PopupMenu forClip (AudioEngine& engine, int clipIndex)
{
    juce::PopupMenu menu;
    const auto& song = engine.getSong();
    if (clipIndex < 0 || clipIndex >= (int) song.playlist.size())
        return menu;
    const auto& clip = song.playlist[(std::size_t) clipIndex];
    if (clip.channel < 0 || clip.channel >= (int) song.channels.size() || song.channels[(std::size_t) clip.channel].instrument != InstrumentKind::audioClip)
        return menu;
    const auto ch = clip.channel;
    const auto& channel = song.channels[(std::size_t) ch];
    if (! AraHost::available())
    {
        menu.addItem (tr ("This build has no ARA hosting"), false, false, [] {});
        return menu;
    }
    const auto plugins = AraHost::araPlugins (engine.getPluginHost());
    for (const auto& d : plugins)
    {
        const auto id = d.createIdentifierString().toStdString();
        const auto on = channel.ara.pluginId == id;
        menu.addItem (d.name, true, on, [&engine, clipIndex, ch, id, name = d.name.toStdString(), on] {
            if (! on)
                engine.setChannelAra (ch, id, name);
            openEditor (engine, clipIndex);
        });
    }
    if (plugins.empty())
        menu.addItem (tr ("No ARA plugin found"), false, false, [] {});
    menu.addSeparator();
    // round 190oq (issue #243): edited through an ARA insert on its mixer track
    if (const auto viaInsert = ara::insertLink (song, ch); viaInsert.active())
    {
        const auto name = lynx::utf8text::toJuce (viaInsert.pluginName);
        menu.addItem (tr ("Edited in {0} on mixer track {1} (ARA insert)", { name, juce::String (channel.mixerTrack) }), false, true, [] {});
        menu.addItem (tr ("Open {0} editor", { name }), [&engine, clipIndex] { openEditor (engine, clipIndex); });
    }
    if (channel.ara.active())
    {
        const auto name = lynx::utf8text::toJuce (channel.ara.pluginName);
        menu.addItem (tr ("Open {0} editor", { name }), [&engine, clipIndex] { openEditor (engine, clipIndex); });
        menu.addItem (tr ("Stop editing in {0}", { name }), [&engine, ch] { stopEditing (engine, ch); }); // (round 190yd: asks first)
    }
    // round 190yd (B12): what the plugin found in the clip, back into the project
    if (ara::effectiveLink (song, ch).active())
    {
        const auto name = lynx::utf8text::toJuce (ara::effectiveLink (song, ch).pluginName);
        menu.addSeparator();
        menu.addItem (tr ("Notes from {0} to a new pattern", { name }), [&engine, clipIndex] { notesToPattern (engine, clipIndex); });
        menu.addItem (tr ("Use {0}'s tempo", { name }), [&engine, clipIndex] { useTempo (engine, clipIndex); });
        menu.addItem (tr ("Use {0}'s key", { name }), [&engine, clipIndex] { useKey (engine, clipIndex); });
        menu.addSeparator();
    }
    menu.addItem (tr ("Find ARA plugins"), [&engine] { findAraPlugins (engine); });
    if (! plugins.empty())
        addWhereItRuns (menu);
    return menu;
}
} // namespace lynx::aramenu
