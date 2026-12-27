#pragma once

// Project packages (REA round 118; FL Studio's "Export > Project data files" and "Zipped loop package" interpreted):
// a .zip holding the project (.lynx) and every sample it uses under "samples/", the project's sample paths rewritten
// to point there; opening one extracts it into a folder of its own and opens the project inside. Also "collect":
// copying the samples a project uses into one folder.

#include <juce_core/juce_core.h>

#include <functional>
#include <map>
#include <string>

#include "core/Song.h"

namespace lynx::ProjectPackage
{
struct Result
{
    int files = 0;            // samples written into the package / folder
    juce::StringArray silent;  // round 193c: collectIntoProject: left where they are, their drive does not answer
    juce::StringArray missing; // samples the project references that are not on this PC (left out)
    // Round 190zb (G-packages): the channels whose engine plays data of this computer's FL Studio installation (GMS'
    // Synth Waves, MiniSynth's oscdata.dat, BooBass' engine DLL...): "<channel>: <path under FL's folder>". Never packed
    // (they are FL Studio's files, installed with it); the other computer needs FL Studio, or plays LYNX's own set where
    // there is one.
    juce::StringArray flData;
};

// Round 190zb: Result::flData for `song` (also used by the dialogs that do not pack)
juce::StringArray flDataUsed (const Song& song);

// Writes `zip` (replaced only once complete) with "<projectName>.lynx" and its samples beside it, flat (FL's zipped loop
// package; round 190oq: was a "samples/" folder — opening either kind works, the paths are relative to the project).
bool exportZip (const Song& song, const juce::String& projectName, const juce::File& zip, Result& result, juce::String& error);

// Copies the project's samples into `folder` (names made unique, existing files are never overwritten); `relink`
// receives original path -> copy (for applyRelocations). FL's "collect project data files".
bool collectSamples (const Song& song, const juce::File& folder, std::map<std::string, std::string>& relink, Result& result,
                     juce::String& error);

// Round 190oq (issue #251): FL's Export › Project data files — copies every file the project uses into `folder`, flat,
// unique names, never overwriting; nothing is re-pointed and no project file is written (FL's own behaviour).
bool copyDataFiles (const Song& song, const juce::File& folder, Result& result, juce::String& error);

// Round 190oq (issue #251): Live's Collect All and Save — the files outside `projectFolder` are copied into
// `projectFolder`/Samples/Imported (unique names); `relink` gets original path -> copy (applyRelocations). Files already
// inside the folder (recordings, earlier collected files) are left alone.
// Round 193c: a drive that sleeps gets a few seconds to wake up; `beforeWaiting` is called first, so the project can be written
// meanwhile. What a drive does not hand over stays where it is, in `result.silent`: the caller has to say so.
bool collectIntoProject (const Song& song, const juce::File& projectFolder, std::map<std::string, std::string>& relink, Result& result,
                         juce::String& error, const std::function<void()>& beforeWaiting = {});

// Extracts a package into a new folder under `destinationRoot` (named after the zip, made unique) and returns the
// project file inside (the first .lynx, else the first .flp; round 190ic: else the first GarageBand .band folder, as
// GarageBand for iOS shares a song); an invalid file on failure.
juce::File extractZip (const juce::File& zip, const juce::File& destinationRoot, juce::String& error);

// Where opened packages are extracted: Documents/LYNX/Projects/Unpacked.
juce::File defaultExtractRoot();

// Round 190ic (issue #184): the GarageBand package (.band folder) `file` is or lies in ("CC Jingle.band", or its
// "projectData" picked in a file dialog that can't choose folders); an invalid file when there is none.
juce::File garageBandPackage (const juce::File& file);
} // namespace lynx::ProjectPackage
