#pragma once
// Flatpak's own updater for LYNX: the UpdateMonitor of the org.freedesktop.portal.Flatpak portal tells which commits
// Flatpak has and installs the update when asked. Linux only (the definitions compile under JUCE_LINUX). It talks to
// the portal through GIO's GDBus: LYNX links libgio-2.0, which the Freedesktop runtime ships and which outside Flatpak
// is a host requirement. No extra sandbox permission (the sandbox may call org.freedesktop.portal.* already).
#include <functional>
#include <memory>
#include <string>

namespace lynx::flatpak
{
// One portal update monitor on its own private session-bus connection, run by its own worker thread.
// Construct, call and destroy it on the JUCE message thread. Events arrive on the message thread, in order, and never
// after the destructor started.
class UpdateMonitor
{
public:
    struct Event
    {
        enum class Kind
        {
            unavailable, // no portal, the portal refused the monitor, or the portal or the bus went away: the
                         // monitor reports nothing more (an install still pending has an unknown result)
            commits,     // UpdateAvailable: the three commits below
            progress,    // installing: `percent`
            done,        // installed; a restart runs it
            empty,       // nothing to install
            failed       // the portal refused the install or it failed
        };
        Kind kind = Kind::unavailable;
        std::string runningCommit, localCommit, remoteCommit; // `commits` only
        int percent = -1; // `progress` only: the whole transaction, 0-100, or -1 when the portal did not say
    };

    // Starts the monitor in the background. The portal checks for updates on its own schedule and says nothing while
    // there is no new commit, so silence means "unknown", not "up to date".
    explicit UpdateMonitor (std::function<void (Event)> onEvent);

    // Closes the monitor, which cancels an install still running, and drops events not delivered yet. Waits for the
    // worker thread: the portal's Close gets at most 0.5 s and unfinished calls 0.2 s; a connection still being set up
    // is cancelled, and the bus connection itself is closed in the background.
    ~UpdateMonitor();

    UpdateMonitor (const UpdateMonitor&) = delete;
    UpdateMonitor& operator= (const UpdateMonitor&) = delete;

    // Asks the portal to install the update. `parentWindow` is the portal's window identifier ("x11:<hex id>", or "").
    // Returns at once: `progress` events, then `done`, `empty` or `failed`, follow; the portal accepting the request is
    // not an installed update. Ignored while an install is pending; answered with `unavailable` once the monitor is gone.
    void install (std::string parentWindow);

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace lynx::flatpak
