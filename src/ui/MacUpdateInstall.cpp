#include "ui/MacUpdateInstall.h"
#include "engine/SafeText.h"
#include "core/MacUpdateSwap.h"

#include "platform/DetachedProcess.h"
#include "engine/SafeWrite.h"

#if ! JUCE_WINDOWS
 #include <sys/wait.h>
 #include <unistd.h>
#endif

namespace lynx::macupdate
{
namespace
{
// Runs a command; true when it exits with 0 (its output in `output`)
bool run (const juce::StringArray& args, juce::String& output, int timeoutMs = 300000)
{
    juce::ChildProcess child;
    if (! child.start (args))
    {
        output = "can't start " + args[0];
        return false;
    }
    output = child.readAllProcessOutput();
    if (! child.waitForProcessToFinish (timeoutMs))
    {
        child.kill();
        output << " (timed out)";
        return false;
    }
    return child.getExitCode() == 0;
}
} // namespace

juce::File installedApp()
{
    // …/LYNX.app/Contents/MacOS/LYNX
    const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    const auto app = exe.getParentDirectory().getParentDirectory().getParentDirectory();
    return app.getFileExtension().equalsIgnoreCase (".app") && app.isDirectory() ? app : juce::File();
}

bool canReplace (const juce::File& app)
{
    // (a translocated copy and an opened dmg are read-only too, so the write access says no as well; the rule says why)
    return app != juce::File() && app.isDirectory() && ! isTranslocated (app.getFullPathName().toStdString()) && app.getParentDirectory().hasWriteAccess() && app.hasWriteAccess();
}

bool isStaged (const juce::File& f) { return f.getFileName().endsWith (".app.update") && f.isDirectory(); }

Staged stage (const juce::File& dmg, const juce::File& installed, const std::function<bool()>& cancelled)
{
    Staged out;
    if (installed == juce::File())
    {
        out.error = "LYNX does not run from an app bundle";
        return out;
    }
    const auto staged = juce::File (juce::String (stagedPathFor (installed.getFullPathName().toStdString())));
    const auto mount = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-update-mount", {}, false);
    if (! mount.createDirectory())
    {
        out.error = "can't create " + mount.getFullPathName();
        return out;
    }
    juce::String output;
    if (! run ({ "/usr/bin/hdiutil", "attach", "-nobrowse", "-readonly", "-noverify", "-mountpoint", mount.getFullPathName(), dmg.getFullPathName() }, output))
    {
        out.error = "hdiutil attach: " + output.trim().getLastCharacters (300);
        mount.deleteRecursively();
        return out;
    }
    const auto detach = [&mount] {
        juce::String ignored;
        run ({ "/usr/bin/hdiutil", "detach", "-force", mount.getFullPathName() }, ignored, 60000);
        mount.deleteRecursively();
    };
    const auto source = mount.getChildFile ("LYNX.app");
    if (! source.isDirectory())
        out.error = "the dmg holds no LYNX.app";
    else if (cancelled && cancelled())
        out.error = "cancelled";
    else
    {
        if (staged.exists())
            staged.deleteRecursively();
        if (! run ({ "/usr/bin/ditto", source.getFullPathName(), staged.getFullPathName() }, output))
            out.error = "ditto: " + output.trim().getLastCharacters (300);
        else if (! run ({ "/usr/bin/codesign", "--verify", "--deep", "--strict", staged.getFullPathName() }, output))
            out.error = "the new app's signature does not verify: " + output.trim().getLastCharacters (300);
        else
        {
            run ({ "/usr/bin/xattr", "-dr", "com.apple.quarantine", staged.getFullPathName() }, output); // (none is fine)
            out.app = staged;
        }
        if (out.app == juce::File())
            staged.deleteRecursively();
    }
    detach();
    return out;
}

juce::File swapResultFile (const juce::File& logFile) { return logFile.getSiblingFile ("update-swap-result.txt"); }

juce::StringArray otherWindows (const juce::File& installed)
{
    juce::StringArray names;
   #if ! JUCE_WINDOWS
    juce::String list;
    // (a UTF-8 locale: else ps writes an umlaut in a path as other characters; an app gets no LANG from macOS)
    if (installed == juce::File() || ! run ({ "/usr/bin/env", "LC_ALL=en_US.UTF-8", "/bin/ps", "-axwwo", "pid=,pgid=,command=" }, list, 10000))
        return names;
    const auto program = installed.getChildFile ("Contents/MacOS/LYNX").getFullPathName().toStdString();
    for (const auto& w : macupdate::otherWindows (list.toStdString(), program, (std::uint32_t) getpgrp()))
        names.add (w.project.empty() ? juce::String() : juce::File (juce::String::fromUTF8 (w.project.c_str())).getFileNameWithoutExtension());
   #else
    juce::ignoreUnused (installed);
   #endif
    return names;
}

bool startSwap (const juce::File& staged, const juce::File& installed, const juce::File& project, const juce::File& logFile, juce::String& error)
{
    SwapPlan plan;
   #if ! JUCE_WINDOWS
    plan.pid = (std::uint32_t) getpid();
    plan.group = (std::uint32_t) getpgrp();
   #endif
    plan.staged = staged.getFullPathName().toStdString();
    plan.target = installed.getFullPathName().toStdString();
    plan.project = project.existsAsFile() ? project.getFullPathName().toStdString() : std::string();
    plan.log = logFile.getFullPathName().toStdString();
    plan.result = swapResultFile (logFile).getFullPathName().toStdString();
    plan.version = JUCE_APPLICATION_VERSION_STRING;
    const auto script = logFile.getSiblingFile ("lynx-swap-update.sh");
    if (! writeSwapScript (script.getFullPathName().toStdString(), plan))
    {
        error = "can't write " + script.getFullPathName();
        return false;
    }
    safewrite::replaceWithText (swapResultFile (logFile), juce::String (swapNotBegun) + "\n");
   #if JUCE_WINDOWS
    error = "only on macOS";
    return false;
   #else
    const auto from = logFile.getSize(); // (0 when there is none)
    const auto pid = platform::startDetached ({ "/bin/sh", script.getFullPathName().toStdString() }, plan.log); // (it outlives LYNX)
    if (pid > 0)
        for (int i = 0; i < 100; ++i) // LYNX quits next: only when the script really waits for it (2 s, the message thread)
        {
            if (scriptWaits (plan.log, from, plan.pid))
                return true;
            juce::Thread::sleep (20);
        }
    if (pid > 0)
    {
        ::kill (-pid, SIGKILL); // (its own group: it must not swap later, when the user quits)
        ::waitpid (pid, nullptr, 0);
    }
    swapResultFile (logFile).deleteFile();
    error = pid > 0 ? "the update's script did not begin" : "can't start /bin/sh, or can't open " + logFile.getFullPathName();
    return false;
   #endif
}
} // namespace lynx::macupdate
