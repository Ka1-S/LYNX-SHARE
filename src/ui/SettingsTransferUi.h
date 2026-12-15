#pragma once

// Round 190zb_b (audit J-profile fc6946): Settings › General › Backup › "Export settings..." / "Import settings..." and
// the start-up step that applies a staged import (core/SettingsTransfer.h says what is in the file and why). Header-only:
// the Settings page, the main window (the notice after an import) and Main.cpp (applyPending, before anything reads
// the settings) include it.

#include <cstdint>
#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/SettingsTransfer.h"
#include "engine/SafeWrite.h"
#include "ui/FileChoosers.h"
#include "ui/I18n.h"

namespace lynx::settingstransfer
{
// The settings files of `folder` the export takes (and their paths in the zip, '/' separated), within the size limits
inline juce::Array<juce::File> filesToExport (const juce::File& folder, juce::StringArray& paths)
{
    juce::Array<juce::File> files;
    paths.clear();
    std::int64_t total = 0;
    const auto take = [&] (const juce::File& f, const juce::String& path) {
        const auto size = f.getSize();
        if (size > maxFileBytes || total + size > maxTotalBytes)
            return;
        total += size;
        files.add (f);
        paths.add (path);
    };
    for (const auto& entry : folder.findChildFiles (juce::File::findFilesAndDirectories, false, "*"))
    {
        const auto name = entry.getFileName();
        if (! exportable (name.toStdString(), entry.isDirectory()))
            continue;
        if (! entry.isDirectory())
        {
            take (entry, name);
            continue;
        }
        for (const auto& inner : entry.findChildFiles (juce::File::findFiles, true, "*"))
            if (const auto path = name + "/" + inner.getRelativePathFrom (entry).replaceCharacter ('\\', '/'); importablePath (path.toStdString()))
                take (inner, path);
    }
    return files;
}

// Writes the zip; the number of settings files in it (0 and `error` when it could not be written)
inline int exportTo (const juce::File& folder, const juce::File& zip, juce::String& error)
{
    juce::StringArray paths;
    const auto files = filesToExport (folder, paths);
    juce::ZipFile::Builder builder;
    for (int i = 0; i < files.size(); ++i)
        builder.addFile (files[i], 9, paths[i]);
    const auto text = manifest (JUCE_APPLICATION_VERSION_STRING, juce::SystemStats::getOperatingSystemName().toStdString(),
                                juce::Time::getCurrentTime().toISO8601 (true).toStdString(), files.size());
    const auto manifestFile = juce::File::createTempFile (".txt");
    manifestFile.replaceWithText (juce::String::fromUTF8 (text.data(), (int) text.size()));
    builder.addFile (manifestFile, 9, juce::String::fromUTF8 (manifestName.data(), (int) manifestName.size()));
    const auto temp = zip.getSiblingFile (zip.getFileName() + ".part");
    bool ok = false;
    {
        juce::FileOutputStream out (temp);
        ok = out.openedOk() && out.setPosition (0) && out.truncate().wasOk() && builder.writeToStream (out, nullptr);
        out.flush();
        ok = ok && ! out.getStatus().failed();
    }
    manifestFile.deleteFile();
    if (! ok || ! temp.moveFileTo (zip))
    {
        temp.deleteFile();
        error = tr ("Could not write {0}", { zip.getFullPathName() });
        return 0;
    }
    return files.size();
}

// What a settings zip holds (an import's question): -1 and `error` when it is not one
inline int countImportable (const juce::File& zipFile, juce::String& version, juce::String& error)
{
    juce::ZipFile zip (zipFile);
    const auto manifestIndex = zip.getIndexOfFileName (juce::String::fromUTF8 (manifestName.data(), (int) manifestName.size()), true);
    std::string fromVersion;
    if (manifestIndex < 0)
    {
        error = tr ("{0} is not a LYNX SHARE settings file", { zipFile.getFileName() });
        return -1;
    }
    {
        std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (manifestIndex));
        if (in == nullptr || ! isManifest (in->readEntireStreamAsString().substring (0, 4096).toStdString(), &fromVersion))
        {
            error = tr ("{0} is not a LYNX SHARE settings file", { zipFile.getFileName() });
            return -1;
        }
    }
    version = juce::String::fromUTF8 (fromVersion.data(), (int) fromVersion.size());
    int count = 0;
    for (int i = 0; i < zip.getNumEntries(); ++i)
        if (const auto* e = zip.getEntry (i); e != nullptr && ! e->isSymbolicLink && importablePath (e->filename.toStdString()) && e->uncompressedSize <= maxFileBytes)
            ++count;
    return count;
}

// Unpacks the importable entries of `zipFile` into `folder`'s staging folder, with the note naming this process; the
// number staged (0 and `error` on failure). An earlier staged import is replaced.
inline int stageImport (const juce::File& zipFile, const juce::File& folder, std::uint32_t pid, std::uint64_t processStart, juce::String& error)
{
    juce::String version;
    if (countImportable (zipFile, version, error) < 0)
        return 0;
    const auto staging = folder.getChildFile (juce::String::fromUTF8 (pendingFolder.data(), (int) pendingFolder.size()));
    if (staging.isDirectory())
        staging.deleteRecursively();
    if (! staging.createDirectory())
    {
        error = tr ("Could not write {0}", { staging.getFullPathName() });
        return 0;
    }
    juce::ZipFile zip (zipFile);
    int staged = 0;
    std::int64_t total = 0;
    for (int i = 0; i < zip.getNumEntries(); ++i)
    {
        const auto* e = zip.getEntry (i);
        if (e == nullptr || e->isSymbolicLink || ! importablePath (e->filename.toStdString()) || e->uncompressedSize > maxFileBytes)
            continue;
        if ((total += e->uncompressedSize) > maxTotalBytes)
            break;
        const auto target = staging.getChildFile (e->filename.replaceCharacter ('\\', '/'));
        if (! target.isAChildOf (staging)) // (importablePath already refuses ".." and absolute paths: a second lock)
            continue;
        target.getParentDirectory().createDirectory();
        std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (i));
        juce::MemoryBlock data;
        if (in == nullptr || in->readIntoMemoryBlock (data, (ssize_t) maxFileBytes + 1) > (size_t) maxFileBytes)
            continue;
        if (target.replaceWithData (data.getData(), data.getSize()))
            ++staged;
    }
    Pending note;
    note.pid = pid;
    note.processStart = processStart;
    note.from = zipFile.getFileName().toStdString();
    const auto noteText = formatPending (note);
    if (staged == 0 || ! staging.getChildFile (juce::String::fromUTF8 (pendingNote.data(), (int) pendingNote.size())).replaceWithText (juce::String::fromUTF8 (noteText.data(), (int) noteText.size())))
    {
        staging.deleteRecursively();
        error = tr ("{0} holds no settings LYNX SHARE can use", { zipFile.getFileName() });
        return 0;
    }
    return staged;
}

// Start-up (Main.cpp, before anything reads the settings): applies a staged import once the LYNX SHARE that staged it
// has quit (`running (pid, start)` says whether it still runs). The files it replaces move into "Settings before the
// import <when>". Returns the number of files applied (0: nothing staged, or not yet).
inline int applyPending (const juce::File& folder, const std::function<bool (std::uint32_t, std::uint64_t)>& running, const juce::String& when)
{
    const auto staging = folder.getChildFile (juce::String::fromUTF8 (pendingFolder.data(), (int) pendingFolder.size()));
    const auto noteFile = staging.getChildFile (juce::String::fromUTF8 (pendingNote.data(), (int) pendingNote.size()));
    if (! noteFile.existsAsFile())
        return 0;
    const auto note = parsePending (noteFile.loadFileAsString().toStdString());
    if (note.pid != 0 && running && running (note.pid, note.processStart))
        return 0; // (the LYNX SHARE that imported still runs: it writes its settings as it quits)
    const auto before = folder.getChildFile (juce::String (beforeImportFolder (when.toStdString())));
    int applied = 0;
    for (const auto& f : staging.findChildFiles (juce::File::findFiles, true, "*"))
    {
        if (f == noteFile)
            continue;
        const auto rel = f.getRelativePathFrom (staging).replaceCharacter ('\\', '/');
        if (! importablePath (rel.toStdString()))
            continue;
        const auto target = folder.getChildFile (rel);
        if (target.existsAsFile())
        {
            const auto kept = before.getChildFile (rel);
            kept.getParentDirectory().createDirectory();
            if (! target.moveFileTo (kept))
                continue; // (in use: left as it is)
        }
        target.getParentDirectory().createDirectory();
        if (f.copyFileTo (target))
            ++applied;
    }
    staging.deleteRecursively();
    const auto done = "from=" + note.from + "\nbefore=" + (before.isDirectory() ? before.getFileName().toStdString() : std::string()) + "\nfiles="
                      + std::to_string (applied) + "\n";
    safewrite::replaceWithText (folder.getChildFile (juce::String::fromUTF8 (doneNote.data(), (int) doneNote.size())), juce::String::fromUTF8 (done.data(), (int) done.size()));
    return applied;
}

// Settings › General › Backup › "Export settings...": where to save the zip, then the result as a notice
inline void chooseExport (const juce::File& folder, std::function<void (int files, const juce::File& zip, const juce::String& error)> done)
{
    auto chooser = ui::makeSharedFileChooser (tr ("Export settings"),
                                              juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                  .getChildFile ("LYNX SHARE settings " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d") + ".zip"),
                                              "*.zip");
    ui::launchChooser (chooser, juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                       [chooser, folder, done] (const juce::FileChooser& fc) {
                           auto zip = fc.getResult();
                           if (zip == juce::File())
                               return;
                           if (! zip.hasFileExtension ("zip"))
                               zip = zip.withFileExtension ("zip");
                           juce::String error;
                           const auto files = exportTo (folder, zip, error);
                           if (done)
                               done (files, zip, error);
                       });
}

// Settings › General › Backup › "Import settings...": the zip, a confirmation, the staging, and the restart notice
inline void chooseImport (const juce::File& folder, std::uint32_t pid, std::uint64_t processStart, std::function<void()> quitNow)
{
    auto chooser = ui::makeSharedFileChooser (tr ("Import settings"), juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.zip");
    ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                       [chooser, folder, pid, processStart, quitNow] (const juce::FileChooser& fc) {
                           const auto zip = fc.getResult();
                           if (! zip.existsAsFile())
                               return;
                           juce::String version, error;
                           const auto count = countImportable (zip, version, error);
                           if (count <= 0)
                           {
                               juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Import settings"),
                                                                       error.isNotEmpty() ? error : tr ("{0} holds no settings LYNX SHARE can use", { zip.getFileName() }));
                               return;
                           }
                           juce::AlertWindow::showOkCancelBox (
                               juce::MessageBoxIconType::QuestionIcon, tr ("Import settings"),
                               tr ("Import {0} settings files from {1} (LYNX SHARE {2})? They replace yours at the next start; the settings they "
                                   "replace are kept in a folder of their own in the settings folder.",
                                   { juce::String (count), zip.getFileName(), version.isNotEmpty() ? version : juce::String ("?") }),
                               tr ("Import"), tr ("Cancel"), nullptr,
                               juce::ModalCallbackFunction::create ([zip, folder, pid, processStart, quitNow] (int result) {
                                   if (result == 0)
                                       return;
                                   juce::String why;
                                   if (stageImport (zip, folder, pid, processStart, why) <= 0)
                                   {
                                       juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Import settings"), why);
                                       return;
                                   }
                                   juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::InfoIcon, tr ("Import settings"),
                                                                       tr ("The imported settings are used when LYNX SHARE starts again."), tr ("Quit now"),
                                                                       tr ("Later"), nullptr, juce::ModalCallbackFunction::create ([quitNow] (int r) {
                                                                           if (r != 0 && quitNow)
                                                                               quitNow();
                                                                       }));
                               }));
                       });
}
} // namespace lynx::settingstransfer
