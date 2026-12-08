#pragma once

// Round 190vj (0.1.34 block C, QUEUE-0.1.34 items 20 and 21; study /mnt/e/lynx-work/ytimport_190uh/STUDY.md §5): the
// "Analyse sample" panel. A floating tool window for one audio file or clip: its tempo (with ÷2 / ×2 and how sure the
// reading is), its key (Camelot code, relative key, the key and scale to set in a pitch corrector), its length in bars
// at the project's tempo and its loudness (LUFS, true peak). "Use in project" sets the project's tempo and key, "Fit to
// the project tempo" warps the clip (Auto-warp) to the project; the file goes to the Playlist by a drag or a button, to
// the Audio editor by a button; "Notes" makes a pattern of it (Convert to MIDI), "Stems" separates a Playlist clip.
//
// It also fetches audio from a link: a direct audio file (.wav, .mp3, .flac, .ogg, .m4a...) or an Internet Archive item.
// The file is saved in Documents/LYNX/Downloaded (listed under the Browser's Recent downloads) and analysed. A short
// notice says the user is responsible for having the rights. Freesound is not offered: its API terms make access keys
// personal and revocable when shared, which an open-source app can't keep (HANDOFF 190vj).
//
// Opened from: the Browser's file menu and its Recent downloads rows, the Channel rack's sample menu, the Playlist's
// audio clip menu, the Tools menu, the notice for a new download, and a file or link dropped on the panel. The analysis
// runs on the panel's worker thread, never on the audio thread; results are kept per file (path + size + time).

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/SampleAnalysis.h"

namespace lynx
{
class AudioEngine;
}

namespace lynx::analysesample
{
struct Source
{
    juce::File file;
    int clip = -1;     // the Playlist clip it came from (its fit and stems act on it); -1: a file
    juce::String link; // the link it was fetched from ("" when none)
};

// Opens the panel on `source` (an open panel takes it instead)
void open (AudioEngine& engine, Source source);
// Opens the panel with its link field focused (and `url` in it)
void openForLink (AudioEngine& engine, const juce::String& url = {});
bool isOpen();

// The main window's Playlist: a file as an audio clip at the song position (returns the new clip's index, -1 if none)
inline std::function<int (const juce::File&)> sendToPlaylist;

// --- links ------------------------------------------------------------------------------------------------------------------
// Fetches `url` into `folder` (a direct audio link, or the chosen audio file of an Internet Archive item: `archiveChoice`
// picks it from the item's list, nullptr = the first). Blocking: a worker thread's job (the panel's, the check's).
// Returns "" and the saved file, or what went wrong (translated). `cancelled` is asked between blocks.
juce::String fetchLink (const juce::String& url, const juce::File& folder, juce::File& saved, const std::function<bool()>& cancelled = {},
                        const std::function<void (double)>& progress = {},
                        const std::function<int (const std::vector<sampleanalysis::ArchiveFile>&)>& archiveChoice = {});

// --- tests / shots -------------------------------------------------------------------------------------------------------
// The Internet Archive's address for metadata and files ("" = https://archive.org): the check points it at a local server
void setArchiveBaseForCheck (const juce::String& base);
// Where the panel saves what a link brings (empty = Documents/LYNX/Downloaded): the checks' own folder (round 190xa)
void setLinkFolderForCheck (const juce::File& folder);
// The panel without a window (shots, --round190vjtest)
std::unique_ptr<juce::Component> makePanel (AudioEngine& engine, Source source);
// Whether its analysis is done, and what it shows ("bpm=120.0;conf=..;key=A minor;camelot=8A;relative=C major;bars=..;lufs=..")
bool panelReady (juce::Component& panel);
juce::String panelState (juce::Component& panel);
// Presses one of its buttons by id: "half", "double", "useInProject", "fit", "sendToPlaylist", "audioEditor", "get" (Get, or
// Cancel while a download runs), "tuneKey" (the "Set key" of Use in project's offer, round 190xa); false if none
bool pressForCheck (juce::Component& panel, const juce::String& id);
// Puts `url` in the link field (round 190xa: then pressForCheck "get")
void setLinkForCheck (juce::Component& panel, const juce::String& url);
} // namespace lynx::analysesample
