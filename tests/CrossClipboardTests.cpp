// Round 190nz (issue #232 stage 2): the cross-window clipboard's text and documents (src/engine/CrossClipboard.h) read
// back exactly, inline and through the side file, and a pasted fragment merges as core/CrossPaste.h says.
#include "engine/CrossClipboard.h"
#include "engine/ProjectFile.h"
#include "core/CrossPaste.h"
#include "core/Effects.h" // round 190zh (makeEffectSlot)
#include "core/Groove.h"
#include "core/LinkTracks.h" // round 190zp-B
#include "ui/ProjectViewState.h" // round 190zc (juce_core only)
#include <cstdio>
#include <stdexcept>

using namespace lynx;
namespace
{
int checks = 0, failures = 0;
#define EXPECT(condition)                                                                    \
    do                                                                                       \
    {                                                                                        \
        ++checks;                                                                            \
        if (! (condition))                                                                   \
        {                                                                                    \
            ++failures;                                                                      \
            std::fprintf (stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);      \
        }                                                                                    \
    } while (false)

juce::File sideFolder()
{
    return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-crossclip-tests");
}

crossclipboard::Payload roundTrip (const crossclipboard::Payload& p, std::size_t limit = crossclipboard::inlineLimit)
{
    const auto text = crossclipboard::clipboardText (p, sideFolder(), limit);
    EXPECT (text.isNotEmpty());
    const auto envelope = crossclipboard::envelopeOf (text);
    EXPECT (envelope.has_value());
    if (! envelope)
        return {};
    EXPECT (envelope->kind == p.kind && envelope->stamp == p.stamp && envelope->pid == p.pid);
    auto back = crossclipboard::open (*envelope);
    EXPECT (back.has_value());
    return back ? *back : crossclipboard::Payload {};
}

crossclipboard::Payload payload (crossclipboard::Kind kind)
{
    crossclipboard::Payload p;
    p.kind = kind;
    p.stamp = juce::Uuid().toString();
    p.pid = 4242;
    p.from = juce::String::fromUTF8 ("Álbum – faixa 2");
    return p;
}

void notes()
{
    auto p = payload (crossclipboard::Kind::notes);
    Note a;
    a.start = 96;
    a.length = 48;
    a.channel = 5; // (the channel does not travel: the paste puts the notes on the channel being edited)
    a.key = 67;
    a.velocity = 0.61f;
    a.pan = -0.25f;
    a.finePitch = 33.0f;
    a.slide = true;
    a.release = 0.2f;
    a.modX = 0.3f;
    a.modY = 0.9f;
    a.colour = 7;
    a.group = 2;
    a.repeat = 3;
    a.chance = 0.5f;
    a.velocityRange = 0.25f;
    a.chanceGroup = 1;
    a.chanceOne = true;
    NoteCurves curves;
    curves.lanes[0] = { { 0.0f, 0.5f }, { 0.5f, 0.75f } };
    a.curves = curves;
    Note b;
    b.start = 0;
    b.key = 48;
    b.muted = true;
    p.notes = { a, b };
    const auto back = roundTrip (p);
    EXPECT (back.from == p.from);
    EXPECT (back.notes.size() == 2u);
    if (back.notes.size() == 2u)
    {
        // sorted by start; every field but the channel kept
        auto expectA = a;
        expectA.channel = 0;
        auto expectB = b;
        expectB.channel = 0;
        EXPECT (back.notes[0].start == 0 && back.notes[0].key == 48 && back.notes[0].muted && back.notes[0].channel == 0);
        EXPECT (back.notes[1].key == 67 && back.notes[1].curves == expectA.curves);
        EXPECT (std::abs (back.notes[1].velocity - a.velocity) < 1.0e-4f && back.notes[1].chanceOne && back.notes[1].repeat == 3);
        EXPECT (back.notes[1].colour == 7 && back.notes[1].group == 2 && back.notes[1].slide);
    }
}

Song source()
{
    auto song = Song::makeDefault();
    ChannelDef lead;
    lead.name = "Lead";
    lead.instrument = InstrumentKind::plugin;
    lead.plugin.id = "VST3-Lead";
    lead.plugin.name = "Lead";
    lead.plugin.state = juce::Base64::toBase64 ("lead state", 10).toStdString();
    song.channels.push_back (lead);
    ChannelDef vox;
    vox.name = "Vox";
    vox.instrument = InstrumentKind::audioClip;
    vox.samplePath = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("vox take.wav").getFullPathName().toStdString();
    song.channels.push_back (vox);
    auto& pattern = song.patterns[0];
    pattern.notes.push_back ({ 0, 96, 5, 72, 0.5f });
    pattern.sortNotes();
    Automation a;
    a.name = "Lead volume";
    a.target = { AutomationTargetKind::channelVolume, 5, 0, 0 };
    a.points = { { 0, 0.1f, 0.2f, 0 }, { 192, 0.8f, 0.0f, 0 } };
    song.automations.push_back (a);
    Groove g;
    g.name = "Shuffle";
    g.timing = 0.7f;
    const auto id = groove::add (song.grooves, g);
    song.clipEnvelopes.push_back ({});
    song.clipEnvelopes.back().pan = { { 0, 0.2f, 0.0f, 0 } };
    song.playlist.clear();
    Clip c;
    c.pattern = 0;
    c.track = 0;
    c.start = 384;
    c.length = 384;
    c.groove = id;
    song.playlist.push_back (c);
    Clip audio;
    audio.kind = ClipKind::audio;
    audio.channel = 6;
    audio.track = 1;
    audio.start = 0;
    audio.length = 192;
    audio.gain = 0.5f;
    audio.envelope = 0;
    song.playlist.push_back (audio);
    Clip automation;
    automation.kind = ClipKind::automation;
    automation.automation = 0;
    automation.track = 2;
    automation.length = 192;
    song.playlist.push_back (automation);
    return song;
}

void clips()
{
    const auto song = source();
    auto p = payload (crossclipboard::Kind::clips);
    p.fragment = crosspaste::clipsFragment (song, song.playlist);
    const auto back = roundTrip (p);
    const auto& f = back.fragment;
    EXPECT (f.channels.size() == p.fragment.channels.size());
    EXPECT (f.playlist.size() == 3u);
    for (std::size_t i = 0; i < juce::jmin (f.channels.size(), p.fragment.channels.size()); ++i)
    {
        EXPECT (f.channels[i].name == p.fragment.channels[i].name);
        EXPECT (f.channels[i].plugin.state == p.fragment.channels[i].plugin.state);
        EXPECT (f.channels[i].samplePath == p.fragment.channels[i].samplePath);
        EXPECT (f.channels[i].instrument == p.fragment.channels[i].instrument);
    }
    if (f.playlist.size() == 3u)
    {
        EXPECT (f.playlist[0].pattern >= 0 && f.patterns[(std::size_t) f.playlist[0].pattern].notes == p.fragment.patterns[0].notes);
        EXPECT (f.playlist[1].gain == 0.5f && f.playlist[1].envelope >= 0);
        EXPECT (f.automations.size() == 1u && f.automations[0].points == p.fragment.automations[0].points);
        EXPECT (f.grooves.grooves.size() == 1u && f.grooves.grooves[0].name == "Shuffle");
    }

    // pasted into another project: Kick..Synth are its own, Lead and Vox come in
    auto other = Song::makeDefault();
    const auto pasted = crosspaste::importClips (other, f);
    EXPECT (pasted.size() == 3u);
    EXPECT (other.channels.size() == 7u && other.channels[5].name == "Lead" && other.channels[6].name == "Vox");
    if (pasted.size() == 3u)
    {
        EXPECT (other.automations[(std::size_t) pasted[2].automation].target.index == 5);
        EXPECT (pasted[1].channel == 6);
        EXPECT (pasted[0].groove != 0);
        // the same paste again (a second Ctrl+V): nothing new in the project
        const auto patterns = other.patterns.size();
        crosspaste::importClips (other, f);
        EXPECT (other.patterns.size() == patterns && other.channels.size() == 7u);
    }
    // a fragment saved through the project's own code never brings a phantom pattern along
    Clip onlyAudio = song.playlist[1];
    auto q = payload (crossclipboard::Kind::clips);
    q.fragment = crosspaste::clipsFragment (song, { onlyAudio });
    const auto audioBack = roundTrip (q);
    auto third = Song::makeDefault();
    const auto patterns = third.patterns.size();
    EXPECT (crosspaste::importClips (third, audioBack.fragment).size() == 1u);
    EXPECT (third.patterns.size() == patterns && third.channels.size() == 6u);
}

void channelsThroughTheSideFile()
{
    auto song = source();
    // a plugin state larger than the inline limit: the clipboard holds a path, the file holds the document
    std::string big (200 * 1024, 'A');
    song.channels[5].plugin.state = big;
    auto p = payload (crossclipboard::Kind::channels);
    p.fragment = crosspaste::channelsFragment (song, { 5, 6 });
    const auto text = crossclipboard::clipboardText (p, sideFolder());
    EXPECT (text.length() < 1000);
    const auto envelope = crossclipboard::envelopeOf (text);
    EXPECT (envelope.has_value() && envelope->file.existsAsFile() && envelope->document.isEmpty());
    const auto back = envelope ? crossclipboard::open (*envelope) : std::nullopt;
    EXPECT (back.has_value());
    if (back)
    {
        EXPECT (back->fragment.channels.size() == 2u);
        EXPECT (back->fragment.channels.size() == 2u && back->fragment.channels[0].plugin.state == big);
        auto other = Song::makeDefault();
        const auto added = crosspaste::importChannels (other, back->fragment, 2);
        EXPECT (added == (std::vector<int> { 2, 3 }) && other.channels[2].name == "Lead" && other.channels[3].name == "Vox");
    }
    // the file gone (another window pruned it, the temp folder was emptied): nothing to paste, no crash
    if (envelope)
    {
        envelope->file.deleteFile();
        EXPECT (! crossclipboard::open (*envelope).has_value());
    }
    // only the newest side files stay
    for (int i = 0; i < 7; ++i)
    {
        auto q = payload (crossclipboard::Kind::channels);
        q.fragment = p.fragment;
        crossclipboard::clipboardText (q, sideFolder());
        juce::Thread::sleep (15);
    }
    EXPECT (sideFolder().findChildFiles (juce::File::findFiles, false, "*.json").size() <= 4);
    EXPECT (sideFolder().findChildFiles (juce::File::findFiles, false, "*.part").isEmpty());
}

void stepsMixerAndPoints()
{
    auto p = payload (crossclipboard::Kind::steps);
    ChannelStepsClipboard::Slot a;
    a.copied = true;
    a.notes = { { 0, 24, 0, 60, 0.7f }, { 96, 24, 0, 60, 0.9f } };
    a.loops = true;
    a.loopSetting = ChannelLoop::nextBeat;
    ChannelStepsClipboard::Slot gap; // (a channel that was not selected)
    ChannelStepsClipboard::Slot empty;
    empty.copied = true; // (a selected channel without notes: a paste clears that channel)
    p.steps.slots = { a, gap, empty };
    const auto steps = roundTrip (p).steps;
    EXPECT (steps.slots.size() == 3u);
    if (steps.slots.size() == 3u)
    {
        EXPECT (steps.slots[0].copied && steps.slots[0].notes.size() == 2u && steps.slots[0].loops && steps.slots[0].loopSetting == ChannelLoop::nextBeat);
        EXPECT (! steps.slots[1].copied && steps.slots[1].notes.empty());
        EXPECT (steps.slots[2].copied && steps.slots[2].notes.empty() && ! steps.slots[2].loops);
    }

    auto m = payload (crossclipboard::Kind::mixerTracks);
    MixerTrack t;
    t.name = "Vocal bus";
    t.colour = 0xff3080c0;
    t.volume = 0.62f;
    t.pan = -0.2f;
    EffectSlot eq;
    eq.kind = EffectKind::limiter;
    eq.params = { 0.5f, 0.25f, 0.75f };
    t.effects.push_back (eq);
    t.sends.push_back ({ 3, 0.5f }); // (routing belongs to the project: it does not travel)
    m.mixerTracks = { t, t };
    const auto tracks = roundTrip (m).mixerTracks;
    EXPECT (tracks.size() == 2u);
    if (! tracks.empty())
    {
        EXPECT (tracks[0].name == "Vocal bus" && tracks[0].colour == 0xff3080c0u);
        EXPECT (std::abs (tracks[0].volume - 0.62f) < 1.0e-4f && std::abs (tracks[0].pan + 0.2f) < 1.0e-4f);
        EXPECT (tracks[0].effects.size() == 1u && tracks[0].effects[0].kind == EffectKind::limiter && tracks[0].effects[0].params.size() >= 3u);
        if (! tracks[0].effects.empty() && tracks[0].effects[0].params.size() >= 3u) // (the effect's own parameter count; the three set kept)
            EXPECT (std::abs (tracks[0].effects[0].params[0] - 0.5f) < 1.0e-4f && std::abs (tracks[0].effects[0].params[2] - 0.75f) < 1.0e-4f);
        EXPECT (tracks[0].sends.empty());
    }

    // round 190zc (C-detailView e8f28f): Device View cards travel with their kind and parameters
    auto dv = payload (crossclipboard::Kind::devices);
    EffectSlot card;
    card.kind = EffectKind::limiter;
    card.params = { 0.5f, 0.25f, 0.75f };
    dv.devices = { card };
    const auto devices = roundTrip (dv).devices;
    EXPECT (devices.size() == 1u);
    if (! devices.empty())
    {
        EXPECT (devices[0].kind == EffectKind::limiter && devices[0].params.size() >= 3u);
        if (devices[0].params.size() >= 3u)
            EXPECT (std::abs (devices[0].params[1] - 0.25f) < 1.0e-4f && std::abs (devices[0].params[2] - 0.75f) < 1.0e-4f);
    }
    EXPECT (crossclipboard::kindFromName ("devices") == crossclipboard::Kind::devices);
    EXPECT (! crossclipboard::fromJson ("{\"lynxClipboard\":1,\"kind\":\"devices\",\"devices\":[]}").has_value());

    auto pts = payload (crossclipboard::Kind::points);
    pts.points.points = { { 0, 0.25f, 0.5f, 2 }, { 96, 1.0f, -0.3f, 0 } };
    pts.points.span = 96;
    const auto points = roundTrip (pts).points;
    EXPECT (points.span == 96 && points.points.size() == 2u);
    if (points.points.size() == 2u)
        EXPECT (points.points[0].mode == 2 && std::abs (points.points[1].tension + 0.3f) < 1.0e-5f && points.points[1].tick == 96);
}

void notOurs()
{
    EXPECT (! crossclipboard::envelopeOf ("hello").has_value());
    EXPECT (! crossclipboard::envelopeOf ("").has_value());
    EXPECT (! crossclipboard::envelopeOf ("LYNX SHARE clipboard 9\nnotes x 1\n{}").has_value()); // (a newer format)
    EXPECT (! crossclipboard::envelopeOf ("LYNX SHARE clipboard 1\nsomething x 1\n{}").has_value());
    // an envelope whose document is not the one it names (half written, edited by hand)
    auto p = payload (crossclipboard::Kind::notes);
    p.notes = { Note {} };
    auto text = crossclipboard::clipboardText (p, sideFolder());
    auto envelope = crossclipboard::envelopeOf (text);
    EXPECT (envelope.has_value());
    if (envelope)
    {
        envelope->stamp = "other";
        EXPECT (! crossclipboard::open (*envelope).has_value());
        envelope->stamp = p.stamp;
        envelope->document = envelope->document.substring (0, envelope->document.length() / 2);
        EXPECT (! crossclipboard::open (*envelope).has_value());
    }
    EXPECT (! crossclipboard::fromJson ("{\"lynxClipboard\":2,\"kind\":\"notes\"}").has_value());
    EXPECT (crossclipboard::kindFromName ("mixerTracks") == crossclipboard::Kind::mixerTracks);
}
// Round 190qt (owner's option A): a project from an FL trial save (Song::flTrialSaved) keeps the mark through a .lynx
// save and reopen; a project without it writes no key (older .lynx files and readers unchanged); clips and channels
// copied to another window carry it in their fragment, mixer track states on the payload
void trialMark190qt()
{
    auto song = source();
    EXPECT (! ProjectFile::toJson (song).contains ("flTrialSaved"));
    juce::String error;
    auto back = ProjectFile::fromJson (ProjectFile::toJson (song), error);
    EXPECT (back.has_value() && ! back->flTrialSaved);
    song.flTrialSaved = true;
    back = ProjectFile::fromJson (ProjectFile::toJson (song), error);
    EXPECT (back.has_value() && back->flTrialSaved);
    if (back) // saved again after the reopen
    {
        const auto twice = ProjectFile::fromJson (ProjectFile::toJson (*back), error);
        EXPECT (twice.has_value() && twice->flTrialSaved);
    }

    auto c = payload (crossclipboard::Kind::clips);
    c.fragment = crosspaste::clipsFragment (song, song.playlist);
    const auto clipsBack = roundTrip (c);
    EXPECT (clipsBack.fragment.flTrialSaved);
    auto other = Song::makeDefault();
    EXPECT (! crosspaste::importClips (other, clipsBack.fragment).empty() && other.flTrialSaved);

    auto ch = payload (crossclipboard::Kind::channels);
    ch.fragment = crosspaste::channelsFragment (song, { 0 });
    const auto channelsBack = roundTrip (ch, 16); // (through the side file)
    EXPECT (channelsBack.fragment.flTrialSaved);

    auto m = payload (crossclipboard::Kind::mixerTracks);
    m.mixerTracks = { song.mixer.size() > 1 ? song.mixer[1] : MixerTrack {} };
    EXPECT (! roundTrip (m).flTrialSaved);
    m.flTrialSaved = true;
    EXPECT (roundTrip (m).flTrialSaved);
}
} // namespace

// Round 190zc (C-playlist ebbd49, C-detailView e8f28f; decision D1 a): the per-user store of project views (the Playlist's
// zoom / scroll, the Device View's page / scroll), never in the .lynx; read back exactly, newest first, 64 kept.
void projectViews190zc()
{
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-views190zc-" + juce::String (juce::Time::currentTimeMillis()));
    const auto file = folder.getChildFile ("project-views.json");
    projectviews::load (file); // (no file yet: empty)
    EXPECT (projectviews::store().projects.isEmpty());
    const juce::File a ("/songs/a.lynx"), b ("/songs/b.lynx");
    auto* o = new juce::DynamicObject();
    o->setProperty ("pixelsPerTick", 0.125);
    o->setProperty ("scrollY", 240);
    projectviews::set (a, "playlist.0", juce::var (o));
    projectviews::set (b, "deviceScroll", 7);
    EXPECT (projectviews::store().dirty);
    projectviews::save();
    EXPECT (! projectviews::store().dirty && file.existsAsFile());
    projectviews::load (file); // read back
    EXPECT (projectviews::store().projects.size() == 2);
    EXPECT ((int) projectviews::get (b, "deviceScroll") == 7);
    EXPECT (std::abs ((double) projectviews::get (a, "playlist.0")["pixelsPerTick"] - 0.125) < 1.0e-9);
    EXPECT ((int) projectviews::get (a, "playlist.0")["scrollY"] == 240);
    EXPECT (projectviews::get (a, "playlist.2").isVoid() && projectviews::get (juce::File ("/songs/c.lynx"), "playlist.0").isVoid());
    EXPECT (projectviews::get (juce::File(), "playlist.0").isVoid());
    projectviews::set (b, "deviceScroll", 7); // the same value again: nothing to write
    EXPECT (! projectviews::store().dirty);
    for (int i = 0; i < projectviews::maxProjects + 3; ++i) // past maxProjects the oldest falls off
        projectviews::set (juce::File ("/songs/n" + juce::String (i) + ".lynx"), "deviceScroll", i);
    EXPECT (projectviews::store().projects.size() == projectviews::maxProjects);
    EXPECT (projectviews::get (a, "playlist.0").isVoid() && projectviews::get (b, "deviceScroll").isVoid());
    EXPECT ((int) projectviews::get (juce::File ("/songs/n" + juce::String (projectviews::maxProjects + 2) + ".lynx"), "deviceScroll") == projectviews::maxProjects + 2);
    file.replaceWithText ("{ not json"); // a damaged file reads as empty
    projectviews::load (file);
    EXPECT (projectviews::store().projects.isEmpty());
    folder.deleteRecursively();
}

// Round 190zc (audit C-automation a324c5): a clip on a mixer track's stereo separation keeps its target through a .lynx
// save and reopen, written by name ("mixerStereo")
void mixerStereo190zc()
{
    auto song = source();
    while (song.mixer.size() < 2)
        song.mixer.emplace_back();
    Automation a;
    a.name = "Separation";
    a.target = { AutomationTargetKind::mixerStereo, 1, 0, 0 };
    AutomationPoint p;
    p.tick = 0;
    p.value = 1.0f;
    a.points = { p };
    song.automations.push_back (a);
    const auto json = ProjectFile::toJson (song);
    EXPECT (json.contains ("\"mixerStereo\""));
    juce::String error;
    const auto back = ProjectFile::fromJson (json, error);
    const AutomationTarget want { AutomationTargetKind::mixerStereo, 1, 0, 0 };
    EXPECT (back.has_value() && ! back->automations.empty() && back->automations.back().target == want);
}

// Round 190zh (audit C-automation a324c5): FL's slot switch, the track EQ, the master pitch and the main swing keep their
// targets through a .lynx save and reopen, written by name (the slot, the EQ quantity · 3 + band kept)
void flTargets190zh()
{
    auto song = source();
    while (song.mixer.size() < 2)
        song.mixer.emplace_back();
    song.mixer[1].effects.push_back (makeEffectSlot (EffectKind::distortion));
    const AutomationTarget targets[] { { AutomationTargetKind::effectEnabled, 1, 0, 0 }, { AutomationTargetKind::mixerEq, 1, 0, 7 },
                                       { AutomationTargetKind::masterPitch, 0, 0, 0 }, { AutomationTargetKind::swing, 0, 0, 0 } };
    for (const auto& t : targets)
    {
        Automation a;
        a.name = "Target";
        a.target = t;
        AutomationPoint p;
        p.tick = 0;
        p.value = 0.75f;
        a.points = { p };
        song.automations.push_back (a);
    }
    const auto json = ProjectFile::toJson (song);
    for (const auto* name : { "\"effectEnabled\"", "\"mixerEq\"", "\"masterPitch\"", "\"swing\"" })
        EXPECT (json.contains (name));
    juce::String error;
    const auto back = ProjectFile::fromJson (json, error);
    EXPECT (back.has_value() && back->automations.size() >= 4);
    if (back.has_value() && back->automations.size() >= 4)
        for (std::size_t k = 0; k < 4; ++k)
            EXPECT (back->automations[back->automations.size() - 4 + k].target == targets[k]);
}

// Round 190zp-B (audit 611380, Live's Link Tracks): the one optional .lynx field "playlistTrackLinks". A project without
// links writes no key (its bytes are what they were before the field existed: linking then unlinking gives the same
// bytes back); a linked project reads back with its links and writes the same bytes again (write -> read -> write).
void trackLinks190zp()
{
    auto song = source();
    song.playlistTracks.resize (6);
    song.playlistTracks[1].name = "Lead";
    song.playlistTracks[2].name = "Vox";
    const auto plain = ProjectFile::toJson (song, false);
    EXPECT (! plain.contains ("playlistTrackLinks"));
    juce::String error;
    auto plainBack = ProjectFile::fromJson (plain, error);
    EXPECT (plainBack.has_value() && ProjectFile::toJson (*plainBack, false) == plain);

    auto linked = song;
    linktracks::link (linked, { 1, 2 });
    linktracks::link (linked, { 4, 5 });
    EXPECT (linked.playlistTracks[1].linkGroup == 1 && linked.playlistTracks[2].linkGroup == 1 && linked.playlistTracks[4].linkGroup == 2);
    const auto once = ProjectFile::toJson (linked, false);
    EXPECT (once.contains ("\"playlistTrackLinks\""));
    auto back = ProjectFile::fromJson (once, error);
    EXPECT (back.has_value());
    if (back)
    {
        EXPECT (back->playlistTracks.size() >= 6 && back->playlistTracks[1].linkGroup == 1 && back->playlistTracks[2].linkGroup == 1
                && back->playlistTracks[3].linkGroup == 0 && back->playlistTracks[5].linkGroup == 2);
        EXPECT (ProjectFile::toJson (*back, false) == once);
    }
    linktracks::unlink (linked, { 1, 2, 4, 5 });
    EXPECT (ProjectFile::toJson (linked, false) == plain);
    // a broken row is skipped, not trusted
    auto odd = juce::JSON::parse (once);
    if (auto* o = odd.getDynamicObject())
        o->setProperty ("playlistTrackLinks", juce::Array<juce::var> { juce::Array<juce::var> { -3, 1 }, juce::Array<juce::var> { 2, 0 } });
    auto oddBack = ProjectFile::fromJson (juce::JSON::toString (odd), error);
    EXPECT (oddBack.has_value() && ! linktracks::anyLinked (*oddBack));
}

// Round 190zp-B (287434): Live's Split Stereo Pan Mode, one optional mixer-track key written only when on
void splitPan190zp()
{
    auto song = source();
    const auto plain = ProjectFile::toJson (song, false);
    EXPECT (! plain.contains ("splitPan"));
    song.mixer[1].splitPan = true;
    song.mixer[1].panLeft = -0.42f;
    song.mixer[1].panRight = 0.5f;
    const auto once = ProjectFile::toJson (song, false);
    juce::String error;
    const auto back = ProjectFile::fromJson (once, error);
    EXPECT (once.contains ("\"splitPan\"") && back.has_value());
    if (back)
    {
        EXPECT (back->mixer[1].splitPan && back->mixer[1].panLeft == -0.42f && back->mixer[1].panRight == 0.5f && ! back->mixer[2].splitPan);
        EXPECT (ProjectFile::toJson (*back, false) == once);
    }
    song.mixer[1].splitPan = false;
    song.mixer[1].panLeft = -1.0f;
    song.mixer[1].panRight = 1.0f;
    EXPECT (ProjectFile::toJson (song, false) == plain);
}

int main()
{
    sideFolder().deleteRecursively();
    notes();
    clips();
    channelsThroughTheSideFile();
    stepsMixerAndPoints();
    notOurs();
    trialMark190qt();
    projectViews190zc();
    mixerStereo190zc();
    flTargets190zh();
    trackLinks190zp();
    splitPan190zp();
    sideFolder().deleteRecursively();
    std::printf ("cross-window clipboard tests: %d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
