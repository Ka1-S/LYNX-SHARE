#pragma once

// FL's Slicex as a channel (round 190l): core/SlicexEngine.h on the channel's state and samples.
//
// A Slicex channel keeps FL's state in ChannelDef::pluginState, deck A's sample in ChannelDef::samplePath and deck B's
// sample, when it has one, in ChannelDef::zones[0].path (the one zone a Slicex channel may have; its other fields are
// not used). The state itself still names both files (or holds their WAVs), so an .flp written from the channel is
// FL's own state; the two paths are where LYNX found or saved the audio on this machine.

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/EngineParams.h"
#include "core/Instruments.h"
#include "core/ModelParams.h"
#include "core/Slicex.h"

namespace lynx
{
std::unique_ptr<Instrument> makeSlicexInstrument (std::shared_ptr<const SampleData> deckA, std::shared_ptr<const SampleData> deckB);

namespace slicex
{
// deck B's sample of a Slicex channel ("" = none), and setting it
const std::string& deckBPath (const ChannelDef& channel) noexcept;
void setDeckBPath (ChannelDef& channel, const std::string& path);

// The beat count of a sample that is a deck by reference (its WAV is not in the state): the file's own (ACID chunk),
// else FL's guess from its length (guessBeats). What the editor writes as the deck's range when it loads the file,
// and what the engine and the editor take the deck's tempo from once the saved range holds the editor's zoom
// (round 190aj)
double sampleBeats (const SampleData& sample) noexcept;

// The deck play line of a Slicex channel's instrument (round 190jd; FL lights the deck's Play button and draws a red line
// over the slice being played): the deck (0 / 1) and the frame of its sample the newest sounding voice reads; deck −1
// when nothing sounds or the instrument is not a Slicex. Any thread.
struct PlayLine
{
    int deck = -1;
    double frame = -1.0;
};
PlayLine playLine (const Instrument* instrument) noexcept;

// Fills an imported channel (FlpImport): the state and the decks' samples (the files it names, resolved with
// `existing`, or the WAVs it holds, stored with `saveEmbedded`). False: not a state LYNX reads, or no deck's audio is
// on this machine.
bool importChannel (ChannelDef& def, const std::vector<std::uint8_t>& state,
                    const std::function<std::string (const std::string&)>& existing,
                    const std::function<std::string (const std::vector<std::uint8_t>&, const std::string&)>& saveEmbedded);

// FL's parameters of Slicex that LYNX automates (round 190ti, Discord 11-30: pitch automation on a sliced break): the
// masters, with FL's own numbers and names (FL 2026's wrapper menu › Browse parameters lists 0 Play / pause, 1 Live
// selection, 2 Master level, 3 Master randomness level, 4 Master LFO level, 5 Master pitch, 6 Modulation X, 7 Modulation Y,
// then the articulator groups'). ProcessParam (Slicex_x64.dll 0x87e4f0) keeps parameter i < 8 in masters[i]; FL's host
// hands it an automation clip's value v as v · 2^30 (REC_FromMIDI), which becomes min + rint(v · (max − min)) over the
// control's range: the stored integer the masters' laws read (core/Slicex.h). The channel's state keeps the masters as
// the integers after the version word (bytes 4 + 4 i). 0 and 1 are not automated (transport and selection of the editor).
inline bool automatable (int param) noexcept { return param >= mVolume && param <= mModY; }
const std::vector<EngineParam>& automationParams();
std::int32_t rawFromValue (int param, float value) noexcept;
} // namespace slicex

namespace modelparams
{
Table slicexModelTable();
} // namespace modelparams
} // namespace lynx
