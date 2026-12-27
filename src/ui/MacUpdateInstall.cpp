#include "ui/MacUpdateInstall.h"
#include "engine/SafeText.h"
#include "core/MacUpdateSwap.h"

#include "platform/DetachedProcess.h"
#include "engine/SafeWrite.h"

#if ! JUCE_WINDOWS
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

bool startSwap (const juce::File& staged, const juce::File& installed, const juce::File& project, const juce::File& logFile, juce::String& error)
{
    SwapPlan plan;
   #if ! JUCE_WINDOWS
    plan.pid = (std::uint32_t) getpid();
   #endif
    plan.staged = staged.getFullPathName().toStdString();
    plan.target = installed.getFullPathName().toStdString();
    plan.project = project.existsAsFile() ? project.getFullPathName().toStdString() : std::string();
    plan.log = logFile.getFullPathName().toStdString();
    plan.result = swapResultFile (logFile).getFullPathName().toStdString();
    const auto script = logFile.getSiblingFile ("lynx-swap-update.sh");
    if (! script.replaceWithText (lynx::utf8text::toJuce (swapScript (plan))))
    {
        error = "can't write " + script.getFullPathName();
        return false;
    }
    safewrite::replaceWithText (swapResultFile (logFile), juce::String (swapNotBegun) + "\n");
   #if JUCE_WINDOWS
    const bool started = false; // (only the macOS build comes here)
   #else
    const bool started = platform::startDetached ({ "/bin/sh", script.getFullPathName().toStdString() }) > 0; // (it outlives LYNX)
   #endif
    if (! started)
    {
        swapResultFile (logFile).deleteFile();
        error = "can't start /bin/sh";
        return false;
    }
    return true;
}
} // namespace lynx::macupdate
