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
#include "core/SessionMixer.h"
#include "core/Song.h"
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
} // namespace lynx::livenewset
