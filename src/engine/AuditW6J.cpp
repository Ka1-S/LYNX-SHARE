// Round 190wy (audit 0.1.35 Wave 6), lane J: headless measuring routes (see AuditW6.h). Owned by lane J only.
// Audit tools: they read and write only the files named on their command line and change no app behaviour.
//
//   --w6j-savefault <source> <target.lynx> [--loops N] [--variant 0|1] [--backups <dir> --keep K] [--norefs]
//       File › Save's own sequence in a loop (MainComponent::writeProjectInBackground): when --backups is given, the file
//       being replaced is first copied into <dir> as "<stem> (overwritten on ... at ...)" (safewrite::copyFile), then the
//       project is written by ProjectFile::save (engine/SafeWrite.h), then the backups of <stem> beyond the newest K are
//       removed (safety::backupsToRemove, as rotateBackups). Two variants alternate (A = the source, B = A with a 4 KB
//       comment), so the file on disk is always one of two known byte strings; both are written first as
//       <target>.refA / .refB. Prints "loop i A|B ok|FAIL <error>" and flushes after each, for a driver that kills the
//       process at random times (scripts/audit/audit-savefault.py). <source>: a project file, or demo:<n>.
//   --w6j-undofuzz <source> <report.json> [--steps N] [--seed S] [--levels L] [--minutes M]
//       random valid edits of 16 kinds through AudioEngine::editSong / editSongStructural / editSongPatternOrder /
//       editLevels (the calls the editors make), random undo / redo walks and history jumps; after each step the song's
//       --projectjson serialisation (ProjectFile::toJson (song, false), the project clock left out as History.h says) is
//       compared with the state recorded at that history position. Memory: getUndoBytes and the process RSS.
//   --w6j-relink <project> <report.json> [--search <dir>]...
//       opens like File › Open (ProjectFile::load with its resolveProjectSamples, or the importer), then runs the Missing
//       files window's automatic search (project folder + the given folders, searchFolderForMissing + relocateByName).
//   --w6j-holdopen <list.txt> <report.tsv>
//       "Open without third-party plugins" over a list of projects: every project opened with the plugins held, saved,
//       read back; the hosted plugins' saved states must come back byte-identical (core/PluginHold.h's rule).
#include "engine/AuditW6.h"

#include <chrono>
#include <cstdio>
#include <deque>
#include <random>

#include "core/History.h"
#include "core/MissingFiles.h"
#include "core/PluginHold.h"
#include "core/ProjectSafety.h"
#include "core/RackOps.h"
#include "core/DemoSongs.h"
#include "engine/AudioEngine.h"
#include "engine/PluginHost.h"
#include "engine/ProjectFile.h"
#include "engine/SafeWrite.h"

namespace lynx::auditw6
{
namespace
{
void say (const juce::String& s)
{
    std::fputs ((s + "\n").toRawUTF8(), stdout);
    std::fflush (stdout);
}

juce::String argAfter (const juce::StringArray& args, const char* key, const juce::String& fallback = {})
{
    const auto i = args.indexOf (key);
    return i >= 0 && i + 1 < args.size() ? args[i + 1].unquoted() : fallback;
}

std::uint64_t fnv (const juce::String& text)
{
    std::uint64_t h = 1469598103934665603ull;
    for (auto* c = text.toRawUTF8(); *c != 0; ++c)
        h = (h ^ (std::uint8_t) *c) * 1099511628211ull;
    return h;
}

double rssMb()
{
    // juce::File, not a narrow file stream (the UnicodePath190vi lint)
    const auto fields = juce::StringArray::fromTokens (juce::File ("/proc/self/statm").loadFileAsString(), " ", "");
    if (fields.size() < 2)
        return -1.0;
    return (double) fields[1].getLargeIntValue() * 4096.0 / 1048576.0;
}

// a project as File › Open reads it (.lynx) or imports it (other formats); demo:<n> = LYNX's demo song n
bool openSource (const juce::String& source, AudioEngine& engine, juce::String& error)
{
    if (source.startsWith ("demo:"))
    {
        engine.setSong (demos::make (juce::jlimit (0, demos::count - 1, source.substring (5).getIntValue())));
        return true;
    }
    const juce::File file (source);
    if (file.hasFileExtension (".lynx"))
    {
        auto song = ProjectFile::load (file, error);
        if (! song)
            return false;
        engine.setSong (std::move (*song));
        return true;
    }
    return engine.importFlpFile (file, error);
}

// ------------------------------------------------------------------------------------------------- save faults
std::vector<safety::BackupFile> backupFilesIn (const juce::File& folder)
{
    std::vector<safety::BackupFile> files;
    for (const auto& f : folder.findChildFiles (juce::File::findFiles, false, juce::String ("*") + ProjectFile::extension))
        files.push_back ({ f.getFileNameWithoutExtension().toStdString(), f.getLastModificationTime().toMilliseconds() });
    return files;
}

juce::File newBackupFileIn (const juce::File& folder, const juce::String& stem, safety::BackupKind kind)
{
    const auto now = juce::Time::getCurrentTime();
    const auto name = safety::backupName (stem.toStdString(), kind, now.getYear(), now.getMonth() + 1, now.getDayOfMonth(), now.getHours(), now.getMinutes());
    const auto unique = safety::uniqueName (name, [&folder] (const std::string& n) {
        return folder.getChildFile (juce::String::fromUTF8 (n.c_str()) + ProjectFile::extension).exists();
    });
    return folder.getChildFile (juce::String::fromUTF8 (unique.c_str()) + ProjectFile::extension);
}

int runSaveFault (const juce::StringArray& args)
{
    const auto i = args.indexOf ("--w6j-savefault");
    const auto source = args[i + 1].unquoted();
    const juce::File target (args[i + 2].unquoted());
    const auto loops = juce::jmax (1, argAfter (args, "--loops", "1000000").getIntValue());
    const juce::File backups (argAfter (args, "--backups"));
    const auto keep = juce::jlimit (1, 100, argAfter (args, "--keep", "5").getIntValue());
    const auto useBackups = args.contains ("--backups");
    const auto first = argAfter (args, "--variant", "0").getIntValue() == 1 ? 1 : 0; // (the variant of loop 0)

    AudioEngine engine (false);
    juce::String error;
    if (! openSource (source, engine, error))
    {
        say ("FAIL open " + source + ": " + error);
        return 2;
    }
    Song a = engine.getSong();
    Song b = a;
    b.info.comments += std::string (4096, 'x');
    const ProjectFile::WindowLayout layout;
    const juce::File refA (target.getFullPathName() + ".refA"), refB (target.getFullPathName() + ".refB");
    if (! args.contains ("--norefs"))
    {
        // (the references through the same writer, so their bytes are what a save writes)
        juce::String e1, e2;
        const auto okA = ProjectFile::save (a, refA, e1, layout);
        const auto okB = ProjectFile::save (b, refB, e2, layout);
        say ("refs " + juce::String (okA && okB ? "ok" : "FAIL " + e1 + " " + e2) + " sizeA=" + juce::String (refA.getSize())
             + " sizeB=" + juce::String (refB.getSize()));
    }
    const auto stem = target.getFileNameWithoutExtension();
    int failures = 0;
    for (int loop = 0; loop < loops; ++loop)
    {
        const auto variant = (loop + first) % 2;
        const auto& song = variant == 0 ? a : b;
        bool backupOk = false;
        if (useBackups && target.existsAsFile())
        {
            backups.createDirectory();
            juce::String why;
            backupOk = safewrite::copyFile (target, newBackupFileIn (backups, stem, safety::BackupKind::overwritten), why);
            if (! backupOk)
                say ("loop " + juce::String (loop) + " backup FAIL " + why);
        }
        juce::String why;
        const auto ok = ProjectFile::save (song, target, why, layout);
        if (backupOk)
            for (const auto& old : safety::backupsToRemove (backupFilesIn (backups), stem.toStdString(), keep))
                backups.getChildFile (juce::String::fromUTF8 (old.c_str()) + ProjectFile::extension).deleteFile();
        say ("loop " + juce::String (loop) + " " + (variant == 0 ? "A" : "B") + " " + (ok ? juce::String ("ok") : "FAIL " + why));
        if (! ok && ++failures >= 3)
            return 1;
    }
    return failures > 0 ? 1 : 0;
}

// ------------------------------------------------------------------------------------------------- undo fuzz
juce::String stateText (const Song& song)
{
    auto copy = song;
    copy.info.workSeconds = 0; // (the project's clock is not part of the history: History.h keepProjectClock)
    copy.info.created = 0;
    return ProjectFile::toJson (copy, false);
}

constexpr int editKinds = 16;
const char* const kindNames[editKinds] = { "note up", "note added", "note deleted", "clip moved", "clip copied", "clip deleted",
                                           "channel level (editLevels)", "mixer level (editLevels)", "tempo", "pattern cloned",
                                           "pattern moved (editSongPatternOrder)", "channel renamed", "channel cloned (structural)",
                                           "channel removed (structural)", "effect slot added / removed (structural)", "automation point moved" };

// one random edit through the engine; false when the song had nothing to edit of that kind (no call made)
bool randomEdit (AudioEngine& engine, std::mt19937& rng, int kind)
{
    const auto& s = engine.getSong();
    const auto pick = [&rng] (std::size_t n) { return n == 0 ? (std::size_t) 0 : (std::size_t) (rng() % n); };
    const auto p = pick (s.patterns.size());
    const auto c = pick (s.channels.size());
    const auto k = pick (s.playlist.size());
    const auto value = (float) (rng() % 1000) / 1000.0f;
    switch (kind)
    {
        case 0:
            if (p >= s.patterns.size() || s.patterns[p].notes.empty())
                return false;
            engine.editSong ([&] (Song& song) {
                auto& n = song.patterns[p].notes[pick (song.patterns[p].notes.size())];
                n.key = n.key < 127 ? n.key + 1 : 0;
            });
            return true;
        case 1:
            if (p >= s.patterns.size() || s.channels.empty())
                return false;
            engine.editSong ([&] (Song& song) {
                Note n;
                n.channel = (int) c;
                n.key = 48 + (int) (rng() % 24);
                n.start = (std::int64_t) (rng() % 64) * ticksPerStep;
                auto& notes = song.patterns[p].notes.edit();
                notes.insert (std::upper_bound (notes.begin(), notes.end(), n, [] (const Note& x, const Note& y) { return x.start < y.start; }), n);
            });
            return true;
        case 2:
            if (p >= s.patterns.size() || s.patterns[p].notes.empty())
                return false;
            engine.editSong ([&] (Song& song) {
                auto& notes = song.patterns[p].notes.edit();
                notes.erase (notes.begin() + (std::ptrdiff_t) pick (notes.size()));
            });
            return true;
        case 3:
            if (s.playlist.empty())
                return false;
            engine.editSong ([&] (Song& song) { song.playlist[k].start += ppq; });
            return true;
        case 4:
            if (s.playlist.empty())
                return false;
            engine.editSong ([&] (Song& song) {
                auto clip = std::as_const (song.playlist)[k];
                clip.start += clip.length > 0 ? clip.length : ppq * 4;
                song.playlist.edit().push_back (clip);
            });
            return true;
        case 5:
            if (s.playlist.empty())
                return false;
            engine.editSong ([&] (Song& song) { song.playlist.edit().erase (song.playlist.edit().begin() + (std::ptrdiff_t) k); });
            return true;
        case 6:
            if (s.channels.empty())
                return false;
            engine.editLevels ([&] (Song& song) { song.channels[c].volume = value; });
            engine.flushLevels();
            return true;
        case 7:
            if (s.mixer.empty())
                return false;
            engine.editLevels ([&] (Song& song) { song.mixer[pick (song.mixer.size())].volume = value; });
            engine.flushLevels();
            return true;
        case 8:
            engine.editSong ([&] (Song& song) { song.bpm = 60.0 + (double) (rng() % 1400) / 10.0; });
            return true;
        case 9:
            if (s.patterns.empty() || s.patterns.size() > 400)
                return false;
            engine.editSong ([&] (Song& song) { clonePattern (song, (int) p); });
            return true;
        case 10:
            if (s.patterns.size() < 2)
                return false;
            engine.editSongPatternOrder ([&] (Song& song) { movePattern (song, (int) p, (rng() % 2) == 0 ? 1 : -1); });
            return true;
        case 11:
            if (s.channels.empty())
                return false;
            engine.editSong ([&] (Song& song) { song.channels[c].name = "Fuzz " + std::to_string (rng() % 10000); });
            return true;
        case 12:
            if (s.channels.empty() || s.channels.size() > 200)
                return false;
            engine.editSongStructural ([&] (Song& song) { cloneChannel (song, (int) c); });
            return true;
        case 13:
            if (s.channels.size() < 2)
                return false;
            engine.editSongStructural ([&] (Song& song) { removeChannels (song, { (int) c }); });
            return true;
        case 14:
        {
            if (s.mixer.empty())
                return false;
            const auto t = pick (s.mixer.size());
            engine.editSongStructural ([&] (Song& song) {
                auto& fx = song.mixer[t].effects.edit();
                if (! fx.empty() && (rng() % 2) == 0)
                    fx.erase (fx.begin() + (std::ptrdiff_t) pick (fx.size()));
                else if (fx.size() < 8)
                {
                    EffectSlot slot;
                    slot.kind = (EffectKind) (rng() % 4); // eq, compressor, delay, reverb
                    fx.push_back (slot);
                }
            });
            return true;
        }
        case 15:
        {
            std::vector<std::size_t> withPoints;
            for (std::size_t a = 0; a < s.automations.size(); ++a)
                if (! s.automations[a].points.empty())
                    withPoints.push_back (a);
            if (withPoints.empty())
                return false;
            const auto a = withPoints[pick (withPoints.size())];
            engine.editSong ([&] (Song& song) {
                auto& pts = song.automations[a].points.edit();
                pts[pick (pts.size())].value = value;
            });
            return true;
        }
        default:
            return false;
    }
}

int runUndoFuzz (const juce::StringArray& args)
{
    const auto i = args.indexOf ("--w6j-undofuzz");
    const auto source = args[i + 1].unquoted();
    const juce::File report (args[i + 2].unquoted());
    const auto steps = juce::jmax (1, argAfter (args, "--steps", "2000").getIntValue());
    const auto seed = (std::uint32_t) argAfter (args, "--seed", "190").getLargeIntValue();
    const auto minutes = argAfter (args, "--minutes", "30").getDoubleValue();

    AudioEngine engine (false);
    juce::String error;
    if (! openSource (source, engine, error))
    {
        say ("FAIL open " + source + ": " + error);
        return 2;
    }
    const auto defaultLevels = engine.getUndoLevels();
    if (args.contains ("--levels"))
        engine.setUndoLevels (argAfter (args, "--levels").getIntValue());
    std::mt19937 rng (seed);
    std::deque<std::uint64_t> hist { fnv (stateText (engine.getSong())) };
    std::array<int, editKinds> kindTried {}, kindStep {}, kindNamed {}, kindNoop {};
    int edits = 0, undos = 0, redos = 0, jumps = 0, mismatches = 0, unrecorded = 0, merged = 0, sizeDrift = 0, generic = 0;
    juce::StringArray firstProblems;
    const auto problem = [&] (const juce::String& s) {
        if (firstProblems.size() < 20)
            firstProblems.add (s);
    };
    std::vector<std::pair<int, double>> memory; // (step, undo bytes)
    double rssStart = rssMb(), rssMax = rssStart;
    const auto t0 = std::chrono::steady_clock::now();
    const auto reconcileSize = [&] (int step) {
        while ((int) hist.size() > engine.getHistorySize() && ! hist.empty())
            hist.pop_front();
        if ((int) hist.size() != engine.getHistorySize())
        {
            ++sizeDrift;
            problem ("step " + juce::String (step) + ": history size " + juce::String (engine.getHistorySize()) + " vs recorded " + juce::String ((int) hist.size()));
            while ((int) hist.size() < engine.getHistorySize())
                hist.push_front (0);
        }
    };
    const auto check = [&] (int step, const char* what) {
        const auto pos = engine.getHistoryPosition();
        const auto h = fnv (stateText (engine.getSong()));
        if (pos < 0 || pos >= (int) hist.size() || hist[(std::size_t) pos] != h)
        {
            ++mismatches;
            problem ("step " + juce::String (step) + " " + what + ": state at history position " + juce::String (pos) + " differs");
            if (pos >= 0 && pos < (int) hist.size())
                hist[(std::size_t) pos] = h; // (go on from what is there)
        }
    };
    int step = 0;
    for (; step < steps; ++step)
    {
        const auto r = rng() % 100;
        if (r < 60 || ! engine.canUndo())
        {
            const auto kind = (int) (rng() % editKinds);
            const auto before = fnv (stateText (engine.getSong()));
            const auto oldPos = engine.getHistoryPosition();
            if (! randomEdit (engine, rng, kind))
                continue;
            ++kindTried[(std::size_t) kind];
            ++edits;
            const auto after = fnv (stateText (engine.getSong()));
            const auto newPos = engine.getHistoryPosition();
            if (newPos == oldPos + 1)
            {
                hist.resize ((std::size_t) oldPos + 1);
                hist.push_back (after);
                ++kindStep[(std::size_t) kind];
                const auto label = engine.getHistoryLabel (newPos);
                if (juce::String (label.text) != "Edit" || label.action != undonames::Action::edit)
                    ++kindNamed[(std::size_t) kind];
                else
                    ++generic;
            }
            else if (newPos == oldPos)
            {
                if (after == before)
                    ++kindNoop[(std::size_t) kind];
                else if (engine.getHistorySize() == (int) hist.size() && ! engine.canRedo())
                {
                    // the edit joined the step before it (or the history was full and dropped its oldest step)
                    hist.resize ((std::size_t) newPos + 1);
                    if (engine.getHistorySize() > 0)
                        hist.back() = after;
                    ++merged;
                }
                else
                {
                    ++unrecorded;
                    problem ("step " + juce::String (step) + " " + kindNames[kind] + ": the song changed without an undo step");
                    hist.resize ((std::size_t) newPos + 1);
                    hist.back() = after;
                }
            }
            else
            {
                // the history trimmed its oldest step while adding this one (levels / bytes cap)
                hist.resize ((std::size_t) oldPos + 1);
                hist.push_back (after);
                ++kindStep[(std::size_t) kind];
                reconcileSize (step);
                if (! hist.empty())
                    hist.back() = after;
            }
            reconcileSize (step);
            check (step, kindNames[kind]);
        }
        else if (r < 80)
        {
            const auto n = 1 + (int) (rng() % 5);
            for (int u = 0; u < n && engine.canUndo(); ++u)
            {
                engine.undo();
                ++undos;
                check (step, "undo");
            }
        }
        else if (r < 95)
        {
            const auto n = 1 + (int) (rng() % 5);
            for (int u = 0; u < n && engine.canRedo(); ++u)
            {
                engine.redo();
                ++redos;
                check (step, "redo");
            }
        }
        else
        {
            const auto target = (int) (rng() % (unsigned) juce::jmax (1, engine.getHistorySize()));
            engine.jumpToHistory (target);
            ++jumps;
            check (step, "history jump");
        }
        if (step % 50 == 0)
        {
            engine.freeRetiredRacks();
            memory.push_back ({ step, (double) engine.getUndoBytes() });
            rssMax = juce::jmax (rssMax, rssMb());
        }
        if (std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() > minutes * 60.0)
            break;
    }
    engine.freeRetiredRacks();
    const auto seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    // walk the whole history back to the start and forward again: every state must come back
    int walkMismatch = 0;
    {
        const auto before = mismatches;
        while (engine.canUndo())
        {
            engine.undo();
            check (step, "final undo walk");
        }
        while (engine.canRedo())
        {
            engine.redo();
            check (step, "final redo walk");
        }
        walkMismatch = mismatches - before;
    }
    auto* o = new juce::DynamicObject();
    o->setProperty ("source", source);
    o->setProperty ("seed", (juce::int64) seed);
    o->setProperty ("steps_requested", steps);
    o->setProperty ("steps_done", step);
    o->setProperty ("seconds", seconds);
    o->setProperty ("undo_levels_default", defaultLevels);
    o->setProperty ("undo_levels", engine.getUndoLevels());
    o->setProperty ("edits", edits);
    o->setProperty ("undos", undos);
    o->setProperty ("redos", redos);
    o->setProperty ("jumps", jumps);
    o->setProperty ("state_mismatches", mismatches);
    o->setProperty ("final_walk_mismatches", walkMismatch);
    o->setProperty ("edits_without_step", unrecorded);
    o->setProperty ("edits_merged", merged);
    o->setProperty ("history_size_drift", sizeDrift);
    o->setProperty ("steps_named_generic", generic);
    o->setProperty ("history_size_end", engine.getHistorySize());
    o->setProperty ("undo_bytes_end", (juce::int64) engine.getUndoBytes());
    o->setProperty ("rss_start_mb", rssStart);
    o->setProperty ("rss_max_mb", rssMax);
    o->setProperty ("song_kb", stateText (engine.getSong()).getNumBytesAsUTF8() / 1024.0);
    juce::Array<juce::var> kinds;
    for (int k = 0; k < editKinds; ++k)
    {
        auto* ko = new juce::DynamicObject();
        ko->setProperty ("kind", kindNames[k]);
        ko->setProperty ("edits", kindTried[(std::size_t) k]);
        ko->setProperty ("undo_steps", kindStep[(std::size_t) k]);
        ko->setProperty ("named", kindNamed[(std::size_t) k]);
        ko->setProperty ("no_change", kindNoop[(std::size_t) k]);
        kinds.add (juce::var (ko));
    }
    o->setProperty ("kinds", kinds);
    juce::Array<juce::var> mem;
    for (const auto& [s, bytes] : memory)
        mem.add (juce::Array<juce::var> { s, bytes });
    o->setProperty ("undo_bytes_by_step", mem);
    o->setProperty ("problems", firstProblems);
    report.replaceWithText (juce::JSON::toString (juce::var (o), false) + "\n");
    say ("undofuzz " + source + " steps=" + juce::String (step) + " edits=" + juce::String (edits) + " undos=" + juce::String (undos)
         + " redos=" + juce::String (redos) + " mismatches=" + juce::String (mismatches) + " unrecorded=" + juce::String (unrecorded));
    return mismatches == 0 && unrecorded == 0 ? 0 : 1;
}

// ------------------------------------------------------------------------------------------------- relink
int runRelink (const juce::StringArray& args)
{
    const auto i = args.indexOf ("--w6j-relink");
    const juce::File project (args[i + 1].unquoted());
    const juce::File report (args[i + 2].unquoted());
    juce::StringArray searches;
    for (int a = 0; a < args.size() - 1; ++a)
        if (args[a] == "--search")
            searches.add (args[a + 1].unquoted());

    AudioEngine engine (false);
    juce::String error;
    const auto exists = [] (const std::string& path) {
        const auto p = juce::String::fromUTF8 (path.c_str());
        return juce::File::isAbsolutePath (p) && juce::File (p).existsAsFile();
    };
    auto* o = new juce::DynamicObject();
    o->setProperty ("project", project.getFullPathName());
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    const auto opened = openSource (project.getFullPathName(), engine, error);
    o->setProperty ("open_ms", juce::Time::getMillisecondCounterHiRes() - t0);
    o->setProperty ("opened", opened);
    o->setProperty ("error", error);
    if (! opened)
    {
        report.replaceWithText (juce::JSON::toString (juce::var (o), false) + "\n");
        return 2;
    }
    const auto& song = engine.getSong();
    const auto referenced = safety::referencedSamples (song);
    juce::StringArray refs, refsExist;
    for (const auto& r : referenced)
    {
        refs.add (juce::String::fromUTF8 (r.c_str()));
        if (exists (r))
            refsExist.add (juce::String::fromUTF8 (r.c_str()));
    }
    o->setProperty ("referenced", refs);
    o->setProperty ("referenced_found_after_open", refsExist);
    // what the open reports as missing: the importer's list, or (a .lynx) the Missing files window's own scan
    std::vector<MissingFile> missing;
    if (project.hasFileExtension (".lynx"))
        missing = findMissingSamples (song, exists);
    else
    {
        missing = engine.getImportReport().missingFiles;
        juce::StringArray relocated;
        for (const auto& [from, to] : engine.getImportReport().relocatedFiles)
            relocated.add (juce::String::fromUTF8 (from.c_str()) + " -> " + juce::String::fromUTF8 (to.c_str()));
        o->setProperty ("importer_relocated", relocated);
    }
    juce::StringArray reported;
    for (const auto& m : missing)
        reported.add (juce::String::fromUTF8 (m.path.c_str()));
    o->setProperty ("reported_missing", reported);
    // the window's automatic search: the project's folder first, then the remembered / Browser folders
    juce::StringArray folders;
    folders.add (project.getParentDirectory().getFullPathName());
    folders.addArray (searches);
    std::vector<std::string> candidates;
    const auto t1 = juce::Time::getMillisecondCounterHiRes();
    for (const auto& f : folders)
    {
        const auto found = searchFolderForMissing (missing, f.toStdString(), [] (const std::string& folder, const std::function<bool (const std::string&, bool)>& onEntry) {
            for (const auto& entry : juce::RangedDirectoryIterator (juce::File (juce::String::fromUTF8 (folder.c_str())), false, "*",
                                                                    juce::File::findFilesAndDirectories))
                if (! onEntry (entry.getFile().getFullPathName().toStdString(), entry.isDirectory()))
                    return;
        }, 200000);
        candidates.insert (candidates.end(), found.begin(), found.end());
    }
    const auto relocated = relocateByName (missing, candidates);
    o->setProperty ("search_ms", juce::Time::getMillisecondCounterHiRes() - t1);
    o->setProperty ("search_folders", folders);
    o->setProperty ("found_by_search", relocated);
    juce::StringArray foundPairs, still;
    for (const auto& m : missing)
        if (! m.found.empty())
            foundPairs.add (juce::String::fromUTF8 (m.path.c_str()) + " -> " + juce::String::fromUTF8 (m.found.c_str()));
        else
            still.add (juce::String::fromUTF8 (m.path.c_str()));
    o->setProperty ("found_pairs", foundPairs);
    o->setProperty ("still_missing", still);
    report.replaceWithText (juce::JSON::toString (juce::var (o), false) + "\n");
    say ("relink " + project.getFileName() + " referenced=" + juce::String (refs.size()) + " reported=" + juce::String (reported.size())
         + " found=" + juce::String (relocated) + " still=" + juce::String (still.size()));
    return 0;
}

// ------------------------------------------------------------------------------------------------- open without plugins
int runHoldOpen (const juce::StringArray& args)
{
    const auto i = args.indexOf ("--w6j-holdopen");
    const juce::File list (args[i + 1].unquoted());
    const juce::File report (args[i + 2].unquoted());
    juce::StringArray files;
    files.addLines (list.loadFileAsString());
    files.removeEmptyStrings();
    juce::String out = "ok\tplugins\tslots_held\tstates_kept\topen_ms\terror\tpath\n";
    report.replaceWithText (out);
    holdPlugins();
    int bad = 0;
    const auto scratch = report.getParentDirectory().getChildFile ("holdopen-tmp.lynx");
    for (const auto& path : files)
    {
        juce::String error;
        AudioEngine engine (false);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        bool ok = false;
        if (juce::File (path).hasFileExtension (".lynx"))
        {
            if (auto song = ProjectFile::load (juce::File (path), error))
            {
                engine.setSongWithPluginsOff (std::move (*song));
                ok = true;
            }
        }
        else
            ok = engine.importFlpFile (juce::File (path), error);
        const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
        int plugins = 0, held = 0;
        bool kept = false;
        if (ok)
        {
            const auto uses = pluginhold::uses (engine.getSong(), pluginHoldState());
            plugins = (int) uses.size();
            held = pluginhold::countOff (engine.getSong(), pluginHoldState());
            const auto before = pluginhold::pluginStates (engine.getSong());
            juce::String e2;
            if (ProjectFile::save (engine.getSong(), scratch, e2))
                if (auto again = ProjectFile::load (scratch, e2))
                    kept = pluginhold::pluginStates (*again) == before;
            if (! kept)
                error = "states changed or save failed " + e2;
        }
        if (! ok || ! kept)
            ++bad;
        out << (ok ? 1 : 0) << "\t" << plugins << "\t" << held << "\t" << (kept ? 1 : 0) << "\t" << juce::String (ms, 0) << "\t"
            << error.replaceCharacters ("\t\n", "  ") << "\t" << path << "\n";
        report.replaceWithText (out);
    }
    scratch.deleteFile();
    endPluginHold();
    say ("holdopen files=" + juce::String (files.size()) + " bad=" + juce::String (bad));
    return 0;
}
} // namespace

int runJ (const juce::StringArray& args)
{
    if (args.contains ("--w6j-savefault"))
        return runSaveFault (args);
    if (args.contains ("--w6j-undofuzz"))
        return runUndoFuzz (args);
    if (args.contains ("--w6j-relink"))
        return runRelink (args);
    if (args.contains ("--w6j-holdopen"))
        return runHoldOpen (args);
    return -1;
}
} // namespace lynx::auditw6
