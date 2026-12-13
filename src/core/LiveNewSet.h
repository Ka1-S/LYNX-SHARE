#pragma once

// Round 190y2 (190xw's leftover, K-layoutClipLaunch / C-clipGrid B01): Live 12's new set has two return tracks, "A Reverb"
// (Live's Reverb) and "B Delay" (Live's Delay), every track's Sends A / B at -inf [Live 12 Trial on this PC: its
// Builtin/Templates/DefaultLiveSet.als, round 190xw l05 / this round's Live capture]. A new, empty song made in the
// Clip-launch layout gets the same two returns (MixerTrack::liveReturn, LYNX's return tracks since round 190kc), their
// devices translated by the .als import's own translators (core/AlsDevices.h: Reverb -> Atrium, Delay -> Echoform), so
// they sound as the same set opened in LYNX does. Nothing is sent to them, so the song sounds as before; their effects
// have Smart disable on (EffectSlot's default: skipped while silent).
//
// The parameters are the values of Live's two devices in that set (a handful of numbers, written here as the XML the
// translators read; the rest fall back to the translators' defaults). No JUCE.

#include <string>

#include "core/AlsDevices.h"
#include "core/AlsImport.h"
#include "core/PlaylistOps.h"
#include "core/SessionMixer.h"
#include "core/Song.h"
#include "core/TrackClips.h"
#include "core/XmlLite.h"

namespace lynx::livenewset
{
// Live's Reverb in the new set's return A (DefaultLiveSet.als, Live 12.4)
inline constexpr const char* reverbXml =
    "<Reverb>"
    "<PreDelay><Manual Value=\"2.5\"/></PreDelay>"
    "<BandHighOn><Manual Value=\"true\"/></BandHighOn><BandLowOn><Manual Value=\"true\"/></BandLowOn>"
    "<BandFreq><Manual Value=\"830\"/></BandFreq><BandWidth><Manual Value=\"5.85\"/></BandWidth>"
    "<ShelfHighOn><Manual Value=\"true\"/></ShelfHighOn><ShelfHiFreq><Manual Value=\"4500\"/></ShelfHiFreq>"
    "<ShelfHiGain><Manual Value=\"0.7\"/></ShelfHiGain><ShelfLowOn><Manual Value=\"false\"/></ShelfLowOn>"
    "<ShelfLoFreq><Manual Value=\"90\"/></ShelfLoFreq><ShelfLoGain><Manual Value=\"0.75\"/></ShelfLoGain>"
    "<ChorusOn><Manual Value=\"true\"/></ChorusOn><SizeModFreq><Manual Value=\"0.02\"/></SizeModFreq>"
    "<SizeModDepth><Manual Value=\"0.02\"/></SizeModDepth><DecayTime><Manual Value=\"2500\"/></DecayTime>"
    "<SpinOn><Manual Value=\"true\"/></SpinOn><EarlyReflectModFreq><Manual Value=\"0.2535530031\"/></EarlyReflectModFreq>"
    "<EarlyReflectModDepth><Manual Value=\"3\"/></EarlyReflectModDepth><DiffuseDelay><Manual Value=\"0.5\"/></DiffuseDelay>"
    "<AllPassGain><Manual Value=\"0.6\"/></AllPassGain><AllPassSize><Manual Value=\"0.4\"/></AllPassSize>"
    "<FreezeOn><Manual Value=\"false\"/></FreezeOn><RoomSize><Manual Value=\"100\"/></RoomSize>"
    "<StereoSeparation><Manual Value=\"100\"/></StereoSeparation><MixReflect><Manual Value=\"1\"/></MixReflect>"
    "<MixDiffuse><Manual Value=\"1\"/></MixDiffuse><MixDirect><Manual Value=\"1\"/></MixDirect>"
    "</Reverb>";

// Live's Delay in the new set's return B: both sides synced to 2 sixteenths, unlinked, no ping-pong, Feedback 21 %, wet
inline constexpr const char* delayXml =
    "<Delay>"
    "<DelayLine_SmoothingMode><Manual Value=\"0\"/></DelayLine_SmoothingMode>"
    "<DelayLine_Link><Manual Value=\"false\"/></DelayLine_Link><DelayLine_PingPong><Manual Value=\"false\"/></DelayLine_PingPong>"
    "<DelayLine_SyncL><Manual Value=\"true\"/></DelayLine_SyncL><DelayLine_SyncR><Manual Value=\"true\"/></DelayLine_SyncR>"
    "<DelayLine_TimeL><Manual Value=\"0.0221\"/></DelayLine_TimeL><DelayLine_TimeR><Manual Value=\"0.0229\"/></DelayLine_TimeR>"
    "<DelayLine_SyncedSixteenthL><Manual Value=\"2\"/></DelayLine_SyncedSixteenthL>"
    "<DelayLine_SyncedSixteenthR><Manual Value=\"2\"/></DelayLine_SyncedSixteenthR>"
    "<DelayLine_OffsetL><Manual Value=\"0\"/></DelayLine_OffsetL><DelayLine_OffsetR><Manual Value=\"0\"/></DelayLine_OffsetR>"
    "<Feedback><Manual Value=\"0.21\"/></Feedback><Freeze><Manual Value=\"false\"/></Freeze>"
    "<Filter_On><Manual Value=\"false\"/></Filter_On><Modulation_Frequency><Manual Value=\"0.5\"/></Modulation_Frequency>"
    "<Modulation_AmountTime><Manual Value=\"0\"/></Modulation_AmountTime>"
    "<Modulation_AmountFilter><Manual Value=\"0\"/></Modulation_AmountFilter>"
    "<DryWet><Manual Value=\"1\"/></DryWet><DryWetMode Value=\"1\"/>"
    "</Delay>";

// The two returns added to `song` (after its inserts); none when it has a return already or no room. Returns how many.
inline int addReturns (Song& song)
{
    if (! sessionmixer::returnsOf (song).empty())
        return 0;
    int added = 0;
    {
        xml::Document doc;
        alsdev::Notes notes;
        EffectSlot slot;
        if (doc.parse (reverbXml) && alsdev::reverbToAtrium (doc.root(), slot, notes))
            if (const auto insert = sessionmixer::insertReturn (song, "Reverb"); insert > 0)
            {
                song.mixer[(std::size_t) insert].effects.push_back (slot);
                ++added;
            }
    }
    {
        xml::Document doc;
        alsdev::Context context;
        context.bpm = song.bpm;
        alsdev::Translated delay;
        if (doc.parse (delayXml) && alsdev::delayToEchoform (doc.root(), context, delay))
            if (const auto insert = sessionmixer::insertReturn (song, "Delay"); insert > 0)
            {
                song.mixer[(std::size_t) insert].effects.push_back (delay.slot);
                ++added;
            }
    }
    return added;
}
// Round 190ye (owner decision, 12-13: "a new song in the Clip-launch layout starts with 2 MIDI + 2 Audio tracks, like
// Live's default set"): Live 12's new set [its Builtin/Templates/DefaultLiveSet.als on this PC; 190xw raw/l05 on screen]
// has the MIDI tracks "1 MIDI" / "2 MIDI" (colours 19, 18) and the audio tracks "3 Audio" / "4 Audio" (colours 20, 21),
// no instrument, no clip, the returns above and the Main. `song` is LYNX's new project (its tempo, its Master and the
// other new-project choices are kept); its channels, patterns and inserts are replaced by those four tracks, made the way
// the .als import makes the same tracks (core/AlsImport.cpp: a MIDI track = an instrument track on its own insert whose
// clips are its own, an audio track = a track linked to its insert), so the set reads as Live's opened in LYNX does.
struct DefaultTrack
{
    const char* name;
    int liveColour; // Live's palette index (alsLiveColour)
    bool midi;
};
inline constexpr DefaultTrack defaultTracks[] = { { "1 MIDI", 19, true }, { "2 MIDI", 18, true }, { "3 Audio", 20, false }, { "4 Audio", 21, false } };

inline void makeDefaultSet (Song& song)
{
    const auto master = song.mixer.empty() ? Song::defaultMixer (0).front() : song.mixer.front();
    song.channels.clear();
    song.patterns.clear();
    song.playlist.clear();
    song.channelGroups.clear();
    song.mixer = Song::defaultMixer ((int) std::size (defaultTracks));
    song.mixer[0] = master;
    if (song.playlistTracks.size() < std::size (defaultTracks))
        song.playlistTracks.resize (std::size (defaultTracks));
    for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
        song.playlistTracks[i] = PlaylistTrack {};
    autolink::setOn (song, true);
    for (int t = 0; t < (int) std::size (defaultTracks); ++t)
    {
        const auto& d = defaultTracks[(std::size_t) t];
        auto& insert = song.mixer[(std::size_t) t + 1];
        insert.name = d.name;
        insert.colour = alsLiveColour (d.liveColour);
        auto& row = song.playlistTracks[(std::size_t) t];
        row.name = d.name;
        row.colour = insert.colour;
        if (d.midi)
        {
            ChannelDef c;
            c.name = d.name;
            c.colour = insert.colour;
            c.volume = 1.0f; // (Live's track at unity, as the import gives it)
            c.mixerTrack = t + 1;
            song.channels.push_back (std::move (c));
            trackmodes::makeInstrumentTrack (song, t, (int) song.channels.size() - 1);
            trackclips::setOwnClips (song, t, true);
        }
        else
            trackmodes::linkToMixerTrack (song, t, t + 1);
    }
    Pattern first;
    first.name = "Pattern 1";
    song.patterns.push_back (std::move (first));
    song.currentPattern = 0;
    addReturns (song);
}
} // namespace lynx::livenewset
